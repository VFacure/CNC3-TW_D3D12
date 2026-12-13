/* TWD3D12Setup: installer and uninstaller for the TWD3D12 layer. The layer uses no engine address, so
   any build of the game is accepted (Tiberium Wars 1.9, the 2025 update 1.10, the 4 GB patch, any store):
   the executable's hash only says whether that exact build was tested. Only a file that is not a
   32-bit Windows executable is refused.
   It never modifies the game executable and never overwrites a file it did not create:
     - no d3d9.dll in the game folder: the layer is installed as d3d9.dll;
     - TWEngine's d3d9.dll present: the layer is installed as TWD3D12.dll and TWEngine.ini gets
       [D3D9] Chain=TWD3D12.dll (TWEngine loads it; the previous Chain value is recorded);
     - any other d3d9.dll: refused (remove it, or install TWEngine, which can chain it).
   Every action is recorded with hashes in TWD3D12.install.txt as it happens. Uninstall finds the
   layer by its marker export wherever it is, removes it and restores Chain=.
   If TWEngine was installed after this layer, TWEngine keeps it as d3d9_chained.dll; uninstall then
   asks to uninstall TWEngine first (TWEngine puts the layer back as d3d9.dll).
   Every build folder of the game is handled (found through the registry, or under the --path game folder):
   RetailExe\1.9 and the 2025 update's RetailExe\1.10 (Kane's Wrath: 1.2 and 1.3), each with its own record;
   one question covers all. --path <a RetailExe\<build> folder> handles that folder only.
   Usage: TWD3D12Setup.exe [status|install|uninstall] [--path <game or RetailExe\1.9 folder>] [--yes] [--dry-run]
   The payload (d3d9.dll, TWD3D12.ini) is appended to this exe by build.ps1. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "twd3d12.h"

#define MANIFEST TWD_PRODUCT_W L".install.txt"
#define CHAINED_NAME TWD_PRODUCT_W L".dll"
#define MAX_FILES 8

typedef struct { char name[64]; uint32_t off, size; char sha[65]; } Entry;
static Entry payload[MAX_FILES]; static unsigned npayload; static uint8_t *self_bytes;
static WCHAR dir[MAX_PATH];                 /* the folder being worked on (one of dirs[]) */
static WCHAR dirs[4][MAX_PATH]; static unsigned ndirs;
static int dry, yes, asked;

static void die(const char *msg) { printf("ERROR: %s\nNothing further was changed.\n", msg); exit(2); }
static void path_of(WCHAR *out, const WCHAR *name) { swprintf(out, MAX_PATH, L"%ls%ls", dir, name); }
static int exists(const WCHAR *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int file_sha(const WCHAR *p, char out[65]) { char c[65]; return twe_identify_file(p, c, out, NULL) >= 0; }
static int has_marker(const WCHAR *p, const char *marker) {
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD n = GetFileSize(f, NULL), got = 0; char *b = malloc(n + 1); int r = 0; size_t ml = strlen(marker);
    if (b && ReadFile(f, b, n, &got, NULL)) for (DWORD i = 0; i + ml <= got && !r; i++) r = !memcmp(b + i, marker, ml);
    free(b); CloseHandle(f); return r;
}
static int is_ours(const WCHAR *p) { return exists(p) && has_marker(p, TWD_PRODUCT "_Version"); }
static int is_twengine(const WCHAR *p) { return exists(p) && has_marker(p, TWD_ENGINE "_Version"); }
static int game_running(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W pe; pe.dwSize = sizeof pe; int r = 0;
    if (s == INVALID_HANDLE_VALUE) return 0;
    if (Process32FirstW(s, &pe)) do { if (!_wcsicmp(pe.szExeFile, TWD_EXE_NAME_W)) r = 1; } while (!r && Process32NextW(s, &pe));
    CloseHandle(s); return r;
}
static int ask(const char *q) {
    if (yes) return 1;
    printf("%s [y/N] ", q); fflush(stdout); char b[16]; if (!fgets(b, sizeof b, stdin)) return 0; return b[0] == 'y' || b[0] == 'Y';
}

static void load_payload(void) {
    WCHAR me[MAX_PATH]; GetModuleFileNameW(NULL, me, MAX_PATH);
    HANDLE f = CreateFileW(me, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) die("cannot read the installer itself");
    DWORD n = GetFileSize(f, NULL), got = 0; self_bytes = malloc(n);
    if (!self_bytes || !ReadFile(f, self_bytes, n, &got, NULL) || got != n || n < 16) die("cannot read the installer itself");
    CloseHandle(f);
    if (memcmp(self_bytes + n - 8, "TWDPAYL1", 8)) die("this installer has no payload (build it with build.ps1)");
    uint32_t count = *(uint32_t *)(self_bytes + n - 16), table = *(uint32_t *)(self_bytes + n - 12);
    if (count == 0 || count > MAX_FILES || (uint64_t)table + count * 136ull > n) die("corrupt payload table");
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *t = self_bytes + table + 136 * i; Entry *e = &payload[i];
        memcpy(e->name, t, 63); e->name[63] = 0; e->off = *(uint32_t *)(t + 64); e->size = *(uint32_t *)(t + 68);
        memcpy(e->sha, t + 72, 64); e->sha[64] = 0;
        if ((uint64_t)e->off + e->size > table) die("corrupt payload entry");
        uint8_t h[32]; char hex[65]; twe_sha256(self_bytes + e->off, e->size, h); twe_hex(h, 32, hex);
        if (strcmp(hex, e->sha)) die("payload checksum mismatch: the installer is damaged");
    }
    npayload = count;
}
static const Entry *payload_file(const char *name) {
    for (unsigned i = 0; i < npayload; i++) if (!_stricmp(payload[i].name, name)) return &payload[i];
    die("payload is missing a file"); return NULL;
}

/* Adds the game folders under `in`: `in` itself when it holds the executable (a RetailExe\<build> folder given
   with --path), else each of its RetailExe\<build> folders that holds it. */
static int try_dir(const WCHAR *in, int all_builds) {
    WCHAR base[MAX_PATH], p[MAX_PATH]; size_t n;
    swprintf(base, MAX_PATH, L"%ls", in); n = wcslen(base);
    while (n && (base[n - 1] == L'\\' || base[n - 1] == L'/')) base[--n] = 0;
    const WCHAR *subs[] = { L"\\", L"\\" TWD_EXE_SUBDIR_W L"\\", L"\\" TWD_EXE_SUBDIR2_W L"\\" };
    unsigned found = 0;
    for (unsigned i = 0; i < 3 && ndirs < 4; i++) {
        if (i == 2 && !all_builds) break;
        swprintf(p, MAX_PATH, L"%ls%ls" TWD_EXE_NAME_W, base, subs[i]);
        if (exists(p)) { swprintf(dirs[ndirs++], MAX_PATH, L"%ls%ls", base, subs[i]); found++; if (i == 0) break; }
    }
    return found > 0;
}
static void find_game(const WCHAR *arg) {
    if (arg) { if (!try_dir(arg, 1)) die(TWD_EXE_NAME " not found in the given folder or its " TWD_EXE_SUBDIR); return; }
    const WCHAR *keys[] = { L"SOFTWARE\\WOW6432Node\\Electronic Arts\\Electronic Arts\\" TWD_REG_KEY_W,
                            L"SOFTWARE\\Electronic Arts\\Electronic Arts\\" TWD_REG_KEY_W };
    for (unsigned i = 0; i < 2; i++) {
        WCHAR v[MAX_PATH]; DWORD sz = sizeof v;
        if (RegGetValueW(HKEY_LOCAL_MACHINE, keys[i], L"installpath", RRF_RT_REG_SZ, NULL, v, &sz) == ERROR_SUCCESS && try_dir(v, 1)) return;
    }
    die(TWD_GAME_NAME " was not found in the registry; pass --path \"<game folder>\"");
}

/* Manifest: "installed <file> - <sha>" and "chain TWEngine.ini <previous Chain or -> -". */
typedef struct { char kind[12]; char a[MAX_PATH], b[MAX_PATH], sha[65]; } Rec;
static Rec recs[16]; static unsigned nrecs;
static void rec(const char *kind, const char *a, const char *b, const char *sha) {
    if (nrecs >= 16) die("too many manifest records");
    Rec *r = &recs[nrecs++]; snprintf(r->kind, sizeof r->kind, "%s", kind); snprintf(r->a, sizeof r->a, "%s", a);
    snprintf(r->b, sizeof r->b, "%s", b && *b ? b : "-"); snprintf(r->sha, sizeof r->sha, "%s", sha);
}
static int read_manifest(void) {
    WCHAR p[MAX_PATH]; path_of(p, MANIFEST); FILE *f = _wfopen(p, L"r"); nrecs = 0;
    if (!f) return 0;
    char line[1024];
    while (fgets(line, sizeof line, f) && nrecs < 16) { Rec r; if (sscanf(line, "%11s %259s %259s %64s", r.kind, r.a, r.b, r.sha) == 4) recs[nrecs++] = r; }
    fclose(f); return 1;
}
static void write_manifest(const char *canon) {
    WCHAR p[MAX_PATH], t[MAX_PATH]; path_of(p, MANIFEST); swprintf(t, MAX_PATH, L"%ls.tmp", p);
    FILE *f = _wfopen(t, L"w"); if (!f) die("cannot write the install manifest");
    fprintf(f, "# " TWD_PRODUCT " install manifest. Uninstall with " TWD_PRODUCT "Setup.exe uninstall. Do not edit.\n");
    fprintf(f, "version %s - -\nexe " TWD_EXE_NAME " - %s\n", TWD_VERSION, canon);
    for (unsigned i = 0; i < nrecs; i++) fprintf(f, "%s %s %s %s\n", recs[i].kind, recs[i].a, recs[i].b, recs[i].sha);
    fclose(f);
    if (!MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) die("cannot write the install manifest");
}
static void write_file(const WCHAR *final, const Entry *e) {
    WCHAR t[MAX_PATH]; swprintf(t, MAX_PATH, L"%ls.twd-tmp", final);
    HANDLE f = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD w = 0;
    if (f == INVALID_HANDLE_VALUE || !WriteFile(f, self_bytes + e->off, e->size, &w, NULL) || w != e->size || !FlushFileBuffers(f)) {
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        DeleteFileW(t); die("cannot write a file into the game folder (permissions? run as administrator)");
    }
    CloseHandle(f);
    char got[65]; if (!file_sha(t, got) || strcmp(got, e->sha)) { DeleteFileW(t); die("written file does not verify"); }
    if (!MoveFileExW(t, final, MOVEFILE_WRITE_THROUGH)) { DeleteFileW(t); die("cannot place a file into the game folder"); }
}
static void ini_chain(WCHAR *out, DWORD cap) { WCHAR p[MAX_PATH]; path_of(p, TWD_ENGINE_W L".ini"); GetPrivateProfileStringW(L"D3D9", L"Chain", L"", out, cap, p); }
static void set_chain(const WCHAR *v) {
    WCHAR p[MAX_PATH]; path_of(p, TWD_ENGINE_W L".ini");
    if (!WritePrivateProfileStringW(L"D3D9", L"Chain", v, p)) die("cannot set Chain= in " TWD_ENGINE ".ini");
    WritePrivateProfileStringW(NULL, NULL, NULL, p);
}

static void where_is_layer(WCHAR *name_out) {
    const WCHAR *cands[] = { L"d3d9.dll", CHAINED_NAME, L"d3d9_chained.dll" };
    name_out[0] = 0;
    for (unsigned i = 0; i < 3; i++) { WCHAR p[MAX_PATH]; path_of(p, cands[i]); if (is_ours(p)) { wcscpy(name_out, cands[i]); return; } }
}

/* A 32-bit Windows executable (MZ, PE, i386, not a DLL): the only requirement on the game file. */
static int is_x86_exe(const WCHAR *p) {
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    uint8_t b[4096]; DWORD got = 0; int ok = ReadFile(f, b, sizeof b, &got, NULL); CloseHandle(f);
    if (!ok || got < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    uint32_t pe = *(uint32_t *)(b + 0x3c);
    if (pe > got - 24 || *(uint32_t *)(b + pe) != IMAGE_NT_SIGNATURE) return 0;
    uint16_t machine = *(uint16_t *)(b + pe + 4), flags = *(uint16_t *)(b + pe + 22);
    return machine == IMAGE_FILE_MACHINE_I386 && !(flags & IMAGE_FILE_DLL);
}

static int status(void) {
    WCHAR exe[MAX_PATH]; char canon[65], file[65]; path_of(exe, TWD_EXE_NAME_W);
    int kind = twe_identify_file(exe, canon, file, NULL), usable = is_x86_exe(exe);
    printf("Game folder: %ls\n" TWD_EXE_NAME ": sha256 %s\n  canonical (LAA cleared) %s -> %s\n", dir, file, canon,
           !usable ? "NOT a 32-bit Windows executable" :
           kind == TWD_EXE_GAME ? "tested build (" TWD_GAME_TITLE ")" : kind == TWD_EXE_UPDATE2025 ? "tested build (" TWD_GAME_TITLE2 ")" :
           "a build not tested yet (the layer works with any build)");
    WCHAR where[MAX_PATH]; where_is_layer(where);
    printf(TWD_PRODUCT ": %s", read_manifest() ? "installed" : "not installed");
    if (where[0]) printf(" (layer file: %ls)", where);
    printf("\n");
    WCHAR d[MAX_PATH]; path_of(d, L"d3d9.dll");
    if (exists(d)) printf("d3d9.dll present: %s\n", is_ours(d) ? TWD_PRODUCT : is_twengine(d) ? TWD_ENGINE : "another Direct3D 9 wrapper");
    return usable;
}

static void uninstall_impl(int verbose);

static void install(void) {
    if (game_running()) die(TWD_GAME_NAME " is running; close it first");
    WCHAR exe[MAX_PATH]; char canon[65], file[65]; path_of(exe, TWD_EXE_NAME_W);
    if (!is_x86_exe(exe)) die("this " TWD_EXE_NAME " is not a 32-bit Windows executable");
    printf("Game folder: %ls\n", dir);
    int kind = twe_identify_file(exe, canon, file, NULL);
    if (kind != TWD_EXE_GAME && kind != TWD_EXE_UPDATE2025)
        printf("Note: this " TWD_EXE_NAME " is not one of the builds tested so far (" TWD_GAME_TITLE ", " TWD_GAME_TITLE2 "). " TWD_PRODUCT
               " uses no engine address, so it is installed anyway.\n");
    if (read_manifest()) {
        printf(TWD_PRODUCT " is already installed; it will be removed and installed again.\n");
        if (!dry) uninstall_impl(0);
    }
    nrecs = 0;
    WCHAR d3d9[MAX_PATH], ini[MAX_PATH], twini[MAX_PATH], target[MAX_PATH], chained[MAX_PATH];
    path_of(d3d9, L"d3d9.dll"); path_of(ini, TWD_PRODUCT_W L".ini"); path_of(twini, TWD_ENGINE_W L".ini"); path_of(chained, CHAINED_NAME);
    int behind_twengine = 0;
    WCHAR prev_chain[MAX_PATH] = L"";
    if (exists(d3d9)) {
        if (is_ours(d3d9)) die("a " TWD_PRODUCT " d3d9.dll is present without its install record; delete it manually first");
        if (!is_twengine(d3d9)) die("another Direct3D 9 wrapper (d3d9.dll) is installed. Remove it first, or install " TWD_ENGINE ", which can chain it");
        if (!exists(twini)) die(TWD_ENGINE "'s d3d9.dll is present but " TWD_ENGINE ".ini is missing; reinstall " TWD_ENGINE " first");
        ini_chain(prev_chain, MAX_PATH);
        if (prev_chain[0] && _wcsicmp(prev_chain, CHAINED_NAME))
            die(TWD_ENGINE " already chains another Direct3D 9 wrapper ([D3D9] Chain= in " TWD_ENGINE ".ini); remove it first");
        behind_twengine = 1;
    }
    if (exists(ini)) die(TWD_PRODUCT ".ini already exists without an install record; delete or rename it first");
    if (behind_twengine && exists(chained)) die(TWD_PRODUCT ".dll already exists without an install record; delete it first");
    wcscpy(target, behind_twengine ? chained : d3d9);
    printf("Plan:\n  add %ls (Direct3D 9 on Direct3D 12, Windows D3D9On12)\n  add " TWD_PRODUCT ".ini\n", behind_twengine ? CHAINED_NAME : L"d3d9.dll");
    if (behind_twengine) printf("  set [D3D9] Chain=%ls in " TWD_ENGINE ".ini (" TWD_ENGINE " loads the layer)\n", CHAINED_NAME);
    printf("  write %ls (the record used by uninstall)\n", MANIFEST);
    if (dry) { printf("Dry run: nothing changed.\n"); return; }
    if (!asked) { if (!ask(ndirs > 1 ? "Install " TWD_PRODUCT " in every folder listed?" : "Install " TWD_PRODUCT " now?")) { printf("Cancelled.\n"); exit(0); } asked = 1; }
    write_file(target, payload_file("d3d9.dll"));
    rec("installed", behind_twengine ? TWD_PRODUCT ".dll" : "d3d9.dll", NULL, payload_file("d3d9.dll")->sha); write_manifest(canon);
    write_file(ini, payload_file(TWD_PRODUCT ".ini"));
    rec("installed", TWD_PRODUCT ".ini", NULL, payload_file(TWD_PRODUCT ".ini")->sha); write_manifest(canon);
    if (behind_twengine) {
        char pv[MAX_PATH]; WideCharToMultiByte(CP_UTF8, 0, prev_chain, -1, pv, sizeof pv, NULL, NULL);
        rec("chain", TWD_ENGINE ".ini", pv, "-"); write_manifest(canon);
        set_chain(CHAINED_NAME);
    }
    printf("Installed%s. To undo: " TWD_PRODUCT "Setup.exe uninstall\n", behind_twengine ? " (loaded through " TWD_ENGINE ")" : "");
}

static void uninstall_impl(int verbose) {
    if (!read_manifest()) { if (verbose) printf(TWD_PRODUCT " is not installed (no %ls).\n", MANIFEST); return; }
    WCHAR where[MAX_PATH]; where_is_layer(where);
    if (!_wcsicmp(where, L"d3d9_chained.dll"))
        die(TWD_ENGINE " was installed after " TWD_PRODUCT " and now loads it as d3d9_chained.dll.\n"
            "Uninstall " TWD_ENGINE " first (" TWD_ENGINE "Setup.exe uninstall puts the layer back as d3d9.dll), then run this again");
    if (dry) { printf("Dry run: would remove the layer (%ls) and " TWD_PRODUCT ".ini.\n", where[0] ? where : L"not found"); return; }
    if (verbose && !asked) { if (!ask(ndirs > 1 ? "Uninstall " TWD_PRODUCT " from every folder listed?" : "Uninstall " TWD_PRODUCT " now?")) { printf("Cancelled.\n"); exit(0); } asked = 1; }
    if (verbose) printf("Game folder: %ls\n", dir);
    WCHAR p[MAX_PATH];
    for (unsigned i = 0; i < nrecs; i++) if (!strcmp(recs[i].kind, "chain")) {
        WCHAR tw[MAX_PATH], cur[MAX_PATH]; path_of(tw, TWD_ENGINE_W L".ini");
        if (exists(tw)) {
            ini_chain(cur, MAX_PATH);
            if (!_wcsicmp(cur, CHAINED_NAME)) {
                WCHAR prev[MAX_PATH] = L""; if (strcmp(recs[i].b, "-")) MultiByteToWideChar(CP_UTF8, 0, recs[i].b, -1, prev, MAX_PATH);
                set_chain(prev);
            }
        }
    }
    if (where[0]) { path_of(p, where); if (!DeleteFileW(p)) die("cannot delete the layer (is the game running?)"); }
    path_of(p, TWD_PRODUCT_W L".ini"); DeleteFileW(p);
    path_of(p, TWD_PRODUCT_W L".log"); DeleteFileW(p);
    path_of(p, MANIFEST); DeleteFileW(p);
    if (verbose) printf("Uninstalled%s.\n", where[0] ? "" : " (the layer file was already gone)");
}

int wmain(int argc, WCHAR **argv) {
    const WCHAR *cmd = NULL, *path = NULL;
    for (int i = 1; i < argc; i++) {
        if (!wcscmp(argv[i], L"--path") && i + 1 < argc) path = argv[++i];
        else if (!wcscmp(argv[i], L"--yes")) yes = 1;
        else if (!wcscmp(argv[i], L"--dry-run")) dry = 1;
        else if (!cmd) cmd = argv[i];
        else { printf("Unknown argument.\n"); return 2; }
    }
    printf(TWD_PRODUCT " %s setup\n", TWD_VERSION);
    load_payload();
    find_game(path);
    if (!cmd) {
        for (unsigned i = 0; i < ndirs; i++) { wcscpy(dir, dirs[i]); status(); }
        printf("\n[I]nstall, [U]ninstall or [Q]uit? "); fflush(stdout);
        char b[16]; if (!fgets(b, sizeof b, stdin)) return 0;
        cmd = (b[0] == 'i' || b[0] == 'I') ? L"install" : (b[0] == 'u' || b[0] == 'U') ? L"uninstall" : L"quit";
        asked = 1;                          /* the menu choice is the confirmation */
    }
    if (!wcscmp(cmd, L"status")) { int ok = 1; for (unsigned i = 0; i < ndirs; i++) { wcscpy(dir, dirs[i]); ok &= status(); } return ok ? 0 : 1; }
    if (!wcscmp(cmd, L"install")) {
        if (!dry && !asked && ndirs > 1) {    /* one question for every folder: show them first */
            printf("Folders:\n"); for (unsigned i = 0; i < ndirs; i++) printf("  %ls\n", dirs[i]);
            if (!ask("Install " TWD_PRODUCT " in every folder listed?")) { printf("Cancelled.\n"); return 0; }
            asked = 1;
        }
        for (unsigned i = 0; i < ndirs; i++) { wcscpy(dir, dirs[i]); install(); }
        return 0;
    }
    if (!wcscmp(cmd, L"uninstall")) {
        if (game_running()) die(TWD_GAME_NAME " is running; close it first");
        if (!dry && !asked && ndirs > 1) {
            printf("Folders:\n"); for (unsigned i = 0; i < ndirs; i++) printf("  %ls\n", dirs[i]);
            if (!ask("Uninstall " TWD_PRODUCT " from every folder listed?")) { printf("Cancelled.\n"); return 0; }
            asked = 1;
        }
        for (unsigned i = 0; i < ndirs; i++) { wcscpy(dir, dirs[i]); uninstall_impl(1); }
        return 0;
    }
    return 0;
}

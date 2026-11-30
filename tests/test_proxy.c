/* Headless test of build\d3d9.dll (TWD3D12). Copies the DLL into build\test_run\{on,off,chain}\ with
   different TWD3D12.ini settings and checks, for each: the marker export, Direct3DCreate9, device
   creation with Tiberium Wars' flags (HWVP|PUREDEVICE, fullscreen not needed), Clear/Present, the
   x87 control word after CreateDevice (must match the native runtime: 24-bit precision, round to
   nearest, as without D3DCREATE_FPU_PRESERVE), and whether Direct3D 12 is really used
   (d3d9on12.dll + d3d12.dll loaded in the process). If ..\CNC3-TW_Engine_Improvements\build\d3d9.dll
   exists, also the chained set-up: TWEngine as d3d9.dll with [D3D9] Chain=TWD3D12.dll.
   Each case runs in a child process so module state does not leak between cases.
   Usage (from build\): test_proxy.exe */
#define COBJMACROS
#include <windows.h>
#include "twd3d12.h"
#include <d3d9.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c, ...) do { if (c) printf("PASS "); else { printf("FAIL "); failures++; } printf(__VA_ARGS__); printf("\n"); } while (0)
static unsigned short cw(void) { unsigned short c; __asm__ volatile("fnstcw %0" : "=m"(c)); return c; }
static void setcw(unsigned short c) { __asm__ volatile("fldcw %0" :: "m"(c)); }

static char here[MAX_PATH];   /* build\ */

static void write_text(const char *path, const char *text) { FILE *f = fopen(path, "wb"); if (f) { fputs(text, f); fclose(f); } }
static int copy(const char *from, const char *to) { return CopyFileA(from, to, FALSE); }

/* Child: load <dll>, create a device, report. Expect 9On12 when want12 = 1. */
static int child(const char *dll, int want12) {
    HMODULE m = LoadLibraryA(dll);
    CHECK(m != NULL, "load %s", dll);
    if (!m) return 1;
    typedef IDirect3D9 *(WINAPI *C9)(UINT);
    C9 c9 = (C9)(void *)GetProcAddress(m, "Direct3DCreate9");
    CHECK(c9 != NULL, "Direct3DCreate9 exported");
    setcw(0x027F);
    IDirect3D9 *d3d = c9 ? c9(D3D_SDK_VERSION) : NULL;
    CHECK(d3d != NULL, "Direct3DCreate9 returns an object");
    if (!d3d) return 1;
    HWND wnd = CreateWindowExW(0, L"STATIC", L"twd", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    D3DPRESENT_PARAMETERS pp; memset(&pp, 0, sizeof pp);
    pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.EnableAutoDepthStencil = TRUE; pp.AutoDepthStencilFormat = D3DFMT_D24S8;
    IDirect3DDevice9 *dev = NULL; setcw(0x027F);
    HRESULT hr = IDirect3D9_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, wnd, 0x50, &pp, &dev);
    unsigned short after = cw();
    CHECK(SUCCEEDED(hr) && dev, "CreateDevice with TW flags 0x50 (hr=0x%08lx)", (unsigned long)hr);
    CHECK(after == 0x007F, "x87 control word after CreateDevice = 007f like the native runtime (got %04x)", after);
    int on12 = GetModuleHandleA("d3d9on12.dll") != NULL && GetModuleHandleA("d3d12.dll") != NULL;
    CHECK(on12 == want12, "Direct3D 12 path %s while the device lives (d3d9on12.dll %s, d3d12.dll %s)", want12 ? "used" : "not used",
          GetModuleHandleA("d3d9on12.dll") ? "loaded" : "absent", GetModuleHandleA("d3d12.dll") ? "loaded" : "absent");
    if (dev) {
        setcw(0x027F);
        CHECK(SUCCEEDED(IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0)), "Clear");
        CHECK(SUCCEEDED(IDirect3DDevice9_BeginScene(dev)) && SUCCEEDED(IDirect3DDevice9_EndScene(dev)), "Begin/EndScene");
        CHECK(SUCCEEDED(IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL)), "Present");
        CHECK(cw() == 0x027F, "Clear/Present leave the control word alone");
        IDirect3DDevice9_Release(dev);
    }
    IDirect3D9_Release(d3d);
    return failures != 0;
}

static int run_child(const char *dll, int want12) {
    char cmd[3 * MAX_PATH]; snprintf(cmd, sizeof cmd, "\"%s\\test_proxy.exe\" --child \"%s\" %d", here, dll, want12);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 1;
    WaitForSingleObject(pi.hProcess, 60000); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return (int)code;
}

static int log_contains(const char *path, const char *s) {
    FILE *f = fopen(path, "rb"); if (!f) return 0; static char b[65536]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    return strstr(b, s) != NULL;
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--child")) return child(argv[2], atoi(argv[3]));
    GetModuleFileNameA(NULL, here, MAX_PATH); *strrchr(here, '\\') = 0;
    char dll[MAX_PATH], d[MAX_PATH], p[MAX_PATH], ini[MAX_PATH];
    snprintf(dll, sizeof dll, "%s\\d3d9.dll", here);
    HMODULE m = LoadLibraryExA(dll, NULL, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(m && GetProcAddress(m, TWD_PRODUCT "_Version") && GetProcAddress(m, "Direct3DCreate9On12Ex"), "marker export " TWD_PRODUCT "_Version and full export set");
    if (m) FreeLibrary(m);

    snprintf(d, sizeof d, "%s\\test_run", here); CreateDirectoryA(d, NULL);
    /* 1. Enabled=1 (default): Direct3D 12. */
    snprintf(d, sizeof d, "%s\\test_run\\on", here); CreateDirectoryA(d, NULL);
    snprintf(p, sizeof p, "%s\\d3d9.dll", d); copy(dll, p);
    snprintf(ini, sizeof ini, "%s\\" TWD_PRODUCT ".ini", d); write_text(ini, "[General]\r\nLog=1\r\n[D3D12]\r\nEnabled=1\r\n");
    CHECK(run_child(p, 1) == 0, "case on: device runs on Direct3D 12");
    snprintf(p, sizeof p, "%s\\" TWD_PRODUCT ".log", d); CHECK(log_contains(p, "(Direct3D 12 path)"), "case on: log says Direct3D 12 path");

    /* 2. Enabled=0: native Direct3D 9. */
    snprintf(d, sizeof d, "%s\\test_run\\off", here); CreateDirectoryA(d, NULL);
    snprintf(p, sizeof p, "%s\\d3d9.dll", d); copy(dll, p);
    snprintf(ini, sizeof ini, "%s\\" TWD_PRODUCT ".ini", d); write_text(ini, "[General]\r\nLog=1\r\n[D3D12]\r\nEnabled=0\r\n");
    CHECK(run_child(p, 0) == 0, "case off: native Direct3D 9, no Direct3D 12 modules");
    snprintf(p, sizeof p, "%s\\" TWD_PRODUCT ".log", d); CHECK(log_contains(p, "Enabled=0"), "case off: log says native");

    /* 3. Chained behind TWEngine: d3d9.dll = TWEngine, TWD3D12.dll = this layer. */
    char twe[MAX_PATH]; snprintf(twe, sizeof twe, "%s\\..\\..\\" TWD_ENGINE_PROJECT "\\build\\d3d9.dll", here);
    if (GetFileAttributesA(twe) != INVALID_FILE_ATTRIBUTES) {
        snprintf(d, sizeof d, "%s\\test_run\\chain", here); CreateDirectoryA(d, NULL);
        snprintf(p, sizeof p, "%s\\d3d9.dll", d); copy(twe, p);
        char p2[MAX_PATH]; snprintf(p2, sizeof p2, "%s\\" TWD_PRODUCT ".dll", d); copy(dll, p2);
        snprintf(ini, sizeof ini, "%s\\" TWD_ENGINE ".ini", d); write_text(ini, "[General]\r\nLog=1\r\n[D3D9]\r\nChain=" TWD_PRODUCT ".dll\r\n");
        snprintf(ini, sizeof ini, "%s\\" TWD_PRODUCT ".ini", d); write_text(ini, "[General]\r\nLog=1\r\n[D3D12]\r\nEnabled=1\r\n");
        CHECK(run_child(p, 1) == 0, "case chain: " TWD_ENGINE " -> " TWD_PRODUCT ".dll runs on Direct3D 12");
        snprintf(p, sizeof p, "%s\\" TWD_PRODUCT ".log", d); CHECK(log_contains(p, "(Direct3D 12 path)"), "case chain: " TWD_PRODUCT " log says Direct3D 12 path");
        snprintf(p, sizeof p, "%s\\" TWD_ENGINE ".log", d); CHECK(log_contains(p, "Direct3DCreate9(32)"), "case chain: " TWD_ENGINE " saw the creation");
    } else printf("SKIP chain case (" TWD_ENGINE " build not found)\n");

    printf(failures ? "FAILED (%d)\n" : "ALL PASSED\n", failures);
    return failures != 0;
}

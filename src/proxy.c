/* TWD3D12: a d3d9.dll that runs the game's Direct3D 9 on Direct3D 12 through the D3D9On12
   translation layer built into Windows 10/11 (exported by the system d3d9.dll as
   Direct3DCreate9On12/Ex). Nothing third-party is shipped. Every other export forwards to the
   system d3d9.dll. If D3D9On12 is unavailable or refuses, the native Direct3D 9 is used (logged).
   Settings: TWD3D12.ini beside this DLL. Log: TWD3D12.log beside this DLL.
   The DLL may be installed as d3d9.dll (alone) or under another name and loaded by TWEngine
   ([D3D9] Chain=); it always loads the system d3d9.dll by full path, never itself. */
#include "twd3d12.h"
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>

static WCHAR dir_[MAX_PATH], ini[MAX_PATH];
static HANDLE logf_ = INVALID_HANDLE_VALUE;
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static HMODULE sys;
static int use_9on12 = -1;     /* -1 undecided, 0 native, 1 D3D9On12 */
__attribute__((used)) FARPROC twd_fns[17];
static const char *const names[17] = {
    "D3DPERF_BeginEvent", "D3DPERF_EndEvent", "D3DPERF_GetStatus", "D3DPERF_QueryRepeatFrame",
    "D3DPERF_SetMarker", "D3DPERF_SetOptions", "D3DPERF_SetRegion", "DebugSetLevel", "DebugSetMute",
    "Direct3D9EnableMaximizedWindowedModeShim", "Direct3DShaderValidatorCreate9", "PSGPError",
    "PSGPSampleTexture", "Direct3DCreate9", "Direct3DCreate9Ex", "Direct3DCreate9On12", "Direct3DCreate9On12Ex"
};
enum { F_CREATE9 = 13, F_CREATE9EX = 14, F_ON12 = 15, F_ON12EX = 16 };
/* Stands in for an export the system d3d9 lacks; only safe for the cdecl no-argument helpers. */
static int missing(void) { return 0; }

static void logline(const char *fmt, ...) {
    if (logf_ == INVALID_HANDLE_VALUE) return;
    char b[512]; SYSTEMTIME t; GetLocalTime(&t);
    int n = snprintf(b, sizeof b, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); int m = vsnprintf(b + n, sizeof b - n - 2, fmt, a); va_end(a);
    if (m < 0) m = 0;
    n += m; if (n > (int)sizeof b - 2) n = sizeof b - 2;
    b[n++] = '\r'; b[n++] = '\n'; DWORD w; WriteFile(logf_, b, n, &w, NULL);
}

static BOOL CALLBACK load(PINIT_ONCE o, PVOID p, PVOID *c) {
    (void)o; (void)p; (void)c;
    if (GetPrivateProfileIntW(L"General", L"Log", 1, ini)) {
        WCHAR lp[MAX_PATH]; swprintf(lp, MAX_PATH, L"%ls" TWD_PRODUCT_W L".log", dir_);
        logf_ = CreateFileW(lp, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    logline(TWD_PRODUCT " %s loaded", TWD_VERSION);
    WCHAR path[MAX_PATH]; UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH - 10) return FALSE;
    lstrcatW(path, L"\\d3d9.dll");
    sys = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!sys) { logline("cannot load the system d3d9.dll (error %lu)", GetLastError()); return FALSE; }
    for (unsigned i = 0; i < 17; i++) {
        twd_fns[i] = GetProcAddress(sys, names[i]);
        if (!twd_fns[i]) twd_fns[i] = (FARPROC)(void *)missing;
    }
    return TRUE;
}
__attribute__((used)) void twd_ensure(void) { DWORD e = GetLastError(); InitOnceExecuteOnce(&once, load, NULL, NULL); SetLastError(e); }
static int usable(unsigned i) { return twd_fns[i] && twd_fns[i] != (FARPROC)(void *)missing; }

/* Register-preserving forwarders: resolve, then tail-jump with the caller's stack untouched. */
#define FWD(nm, i) __attribute__((naked)) void fwd_##nm(void) { \
    __asm__ volatile("pushl %ecx\n\tpushl %edx\n\tcall _twd_ensure\n\tpopl %edx\n\tpopl %ecx\n\t" \
                     "jmp *(_twd_fns+" #i "*4)"); }
FWD(D3DPERF_BeginEvent, 0) FWD(D3DPERF_EndEvent, 1) FWD(D3DPERF_GetStatus, 2) FWD(D3DPERF_QueryRepeatFrame, 3)
FWD(D3DPERF_SetMarker, 4) FWD(D3DPERF_SetOptions, 5) FWD(D3DPERF_SetRegion, 6) FWD(DebugSetLevel, 7)
FWD(DebugSetMute, 8) FWD(Direct3D9EnableMaximizedWindowedModeShim, 9) FWD(Direct3DShaderValidatorCreate9, 10)
FWD(PSGPError, 11) FWD(PSGPSampleTexture, 12) FWD(Direct3DCreate9On12, 15) FWD(Direct3DCreate9On12Ex, 16)

/* D3D9ON12_ARGS (d3d9on12.h, Windows SDK). */
typedef struct { BOOL Enable9On12; IUnknown *pD3D12Device; IUnknown *ppD3D12Queues[2]; UINT NumQueues; UINT NodeMask; } Args9On12;

static int want_9on12(void) {
    if (use_9on12 < 0) {
        int en = (int)GetPrivateProfileIntW(L"D3D12", L"Enabled", 1, ini);
        use_9on12 = en && usable(F_ON12);
        if (!en) logline("[D3D12] Enabled=0: using the native Direct3D 9");
        else if (!usable(F_ON12)) logline("D3D9On12 is not available on this Windows; using the native Direct3D 9");
    }
    return use_9on12;
}

void *WINAPI twd_Direct3DCreate9(UINT sdk) {
    twd_ensure();
    void *d3d = NULL;
    if (want_9on12()) {
        Args9On12 a; ZeroMemory(&a, sizeof a); a.Enable9On12 = TRUE;
        typedef void *(WINAPI *Fn)(UINT, Args9On12 *, UINT);
        d3d = ((Fn)(void *)twd_fns[F_ON12])(sdk, &a, 1);
        logline("Direct3DCreate9On12(%u) -> %p%s", sdk, d3d, d3d ? " (Direct3D 12 path)" : "; falling back to the native Direct3D 9");
    }
    if (!d3d && usable(F_CREATE9)) {
        typedef void *(WINAPI *Fn)(UINT);
        d3d = ((Fn)(void *)twd_fns[F_CREATE9])(sdk);
        logline("Direct3DCreate9(%u) -> %p (native)", sdk, d3d);
    }
    return d3d;
}

HRESULT WINAPI twd_Direct3DCreate9Ex(UINT sdk, void **out) {
    twd_ensure();
    HRESULT hr;
    if (want_9on12() && usable(F_ON12EX)) {
        Args9On12 a; ZeroMemory(&a, sizeof a); a.Enable9On12 = TRUE;
        typedef HRESULT (WINAPI *Fn)(UINT, Args9On12 *, UINT, void **);
        hr = ((Fn)(void *)twd_fns[F_ON12EX])(sdk, &a, 1, out);
        logline("Direct3DCreate9On12Ex(%u) -> 0x%08lx", sdk, (unsigned long)hr);
        if (SUCCEEDED(hr)) return hr;
    }
    if (!usable(F_CREATE9EX)) { if (out) *out = NULL; return E_NOTIMPL; }
    typedef HRESULT (WINAPI *Fn)(UINT, void **);
    hr = ((Fn)(void *)twd_fns[F_CREATE9EX])(sdk, out);
    logline("Direct3DCreate9Ex(%u) -> 0x%08lx (native)", sdk, (unsigned long)hr);
    return hr;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        DWORD n = GetModuleFileNameW(h, dir_, MAX_PATH);
        if (!n || n >= MAX_PATH) dir_[0] = 0;
        else { WCHAR *s = dir_ + n; while (s > dir_ && s[-1] != L'\\' && s[-1] != L'/') s--; *s = 0; }
        swprintf(ini, MAX_PATH, L"%ls" TWD_PRODUCT_W L".ini", dir_);
    }
    return TRUE;
}

/* Marker export: the installers recognise this DLL by this name, whatever the file is called. */
const char *WINAPI TWD3D12_Version(void) { return TWD_PRODUCT " " TWD_VERSION; }

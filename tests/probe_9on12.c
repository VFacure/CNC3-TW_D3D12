/* Probe (not a pass/fail test): native Direct3D 9 versus D3D9On12 on this machine.
   Device creation with TW's flags, x87 control word and MXCSR after each step (determinism
   relevance), and the CPU cost of a batch of typical calls. Usage: probe_9on12.exe */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <string.h>

typedef struct { BOOL Enable9On12; IUnknown *pD3D12Device; IUnknown *ppD3D12Queues[2]; UINT NumQueues; UINT NodeMask; } ARGS9ON12;
typedef IDirect3D9 *(WINAPI *Create9)(UINT);
typedef IDirect3D9 *(WINAPI *Create9On12)(UINT, ARGS9ON12 *, UINT);

static unsigned short cw(void) { unsigned short c; __asm__ volatile("fnstcw %0" : "=m"(c)); return c; }
static void setcw(unsigned short c) { __asm__ volatile("fldcw %0" :: "m"(c)); }
static unsigned mxcsr(void) { unsigned m; __asm__ volatile("stmxcsr %0" : "=m"(m)); return m; }
static void setmx(unsigned m) { __asm__ volatile("ldmxcsr %0" :: "m"(m)); }
static void reset_fp(void) { setcw(0x027F); setmx(0x1F80); }   /* 53-bit precision: distinct from D3D's 24-bit */

typedef struct { float x, y, z, rhw; DWORD c; } V;
int main(int argc, char **argv) {
    HMODULE d = LoadLibraryExA("d3d9.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    Create9 c9 = (Create9)(void *)GetProcAddress(d, "Direct3DCreate9");
    Create9On12 c12 = (Create9On12)(void *)GetProcAddress(d, "Direct3DCreate9On12");
    printf("system d3d9: Direct3DCreate9=%p Direct3DCreate9On12=%p\n", (void *)c9, (void *)c12);
    HWND wnd = CreateWindowExW(0, L"STATIC", L"probe", WS_OVERLAPPEDWINDOW, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    DWORD flags_list[2] = { 0x50, 0x52 };   /* TW: HWVP|PURE; and with FPU_PRESERVE */
    for (int mode = 0; mode < 2; mode++) for (int fi = 0; fi < 2; fi++) {
        DWORD flags = flags_list[fi];
        reset_fp();
        IDirect3D9 *d3d;
        if (mode == 0) d3d = c9(D3D_SDK_VERSION);
        else { ARGS9ON12 a; memset(&a, 0, sizeof a); a.Enable9On12 = TRUE; d3d = c12 ? c12(D3D_SDK_VERSION, &a, 1) : NULL; }
        printf("\n[%s flags=0x%02lx] create: d3d=%p cw=%04x mxcsr=%04x\n", mode ? "9On12" : "native", flags, (void *)d3d, cw(), mxcsr());
        if (!d3d) continue;
        D3DADAPTER_IDENTIFIER9 id; if (SUCCEEDED(IDirect3D9_GetAdapterIdentifier(d3d, 0, 0, &id))) printf("  adapter: %s / %s\n", id.Description, id.Driver);
        D3DPRESENT_PARAMETERS pp; memset(&pp, 0, sizeof pp);
        pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferCount = 2;
        pp.EnableAutoDepthStencil = TRUE; pp.AutoDepthStencilFormat = D3DFMT_D24S8; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
        IDirect3DDevice9 *dev = NULL; reset_fp();
        HRESULT hr = IDirect3D9_CreateDevice(d3d, 0, D3DDEVTYPE_HAL, wnd, flags, &pp, &dev);
        printf("  CreateDevice hr=0x%08lx cw=%04x mxcsr=%04x\n", (unsigned long)hr, cw(), mxcsr());
        if (FAILED(hr)) { IDirect3D9_Release(d3d); continue; }
        reset_fp(); IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
        printf("  after Clear cw=%04x\n", cw());
        reset_fp(); IDirect3DDevice9_BeginScene(dev); IDirect3DDevice9_EndScene(dev); IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL);
        printf("  after Begin/End/Present cw=%04x mxcsr=%04x\n", cw(), mxcsr());
        reset_fp(); hr = IDirect3DDevice9_Reset(dev, &pp);
        printf("  Reset hr=0x%08lx cw=%04x\n", (unsigned long)hr, cw());
        /* CPU cost: 2000 small draws with a state change each, 50 frames. */
        V v[3] = { { 10, 10, 0.5f, 1, 0xffff0000 }, { 200, 10, 0.5f, 1, 0xff00ff00 }, { 10, 200, 0.5f, 1, 0xff0000ff } };
        IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
        int frames = argc > 1 ? atoi(argv[1]) : 50;
        for (int fr = 0; fr < frames; fr++) {
            IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
            IDirect3DDevice9_BeginScene(dev);
            for (int i = 0; i < 2000; i++) {
                IDirect3DDevice9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, i & 1);
                IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 1, v, sizeof(V));
            }
            IDirect3DDevice9_EndScene(dev);
            IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL);
        }
        QueryPerformanceCounter(&t1);
        printf("  %d frames x 2000 draws: %.2f ms per frame\n", frames, (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart / frames);
        IDirect3DDevice9_Release(dev); IDirect3D9_Release(d3d);
    }
    return 0;
}

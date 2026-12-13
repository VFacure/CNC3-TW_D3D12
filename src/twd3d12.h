/* TWD3D12 / KWD3D12: shared declarations and the game profile.
   Default: Tiberium Wars 1.9 (TWD3D12). Built with -DTWD_GAME_KW: Kane's Wrath 1.2 (KWD3D12, the KW
   edition in ..\CNC3-KW_D3D12, built from this source). */
#pragma once
#include <windows.h>
#include <stdint.h>

/* Product versions (build.ps1 reads them from here). */
#define TWD_TW_VERSION "1.0.1"
#define TWD_KW_VERSION "1.0.1"

#ifdef TWD_GAME_KW
#  define TWD_VERSION      TWD_KW_VERSION
#  define TWD_PRODUCT      "KWD3D12"
#  define TWD_PRODUCT_W    L"KWD3D12"
#  define TWD_ENGINE       "KWEngine"       /* the engine-improvements package that can chain this layer */
#  define TWD_ENGINE_W     L"KWEngine"
#  define TWD_ENGINE_PROJECT "CNC3-KW_Engine_Improvements"
#  define TWD_GAME_TITLE   "Kane's Wrath 1.2"
#  define TWD_GAME_NAME    "Kane's Wrath"
#  define TWD_EXE_NAME     "cnc3ep1.dat"
#  define TWD_EXE_NAME_W   L"cnc3ep1.dat"
#  define TWD_EXE_SUBDIR   "RetailExe\\1.2"
#  define TWD_EXE_SUBDIR_W L"RetailExe\\1.2"
#  define TWD_REG_KEY_W    L"Command and Conquer 3 Kanes Wrath"
#  define TWD_EXE_SHA      "42a95042f8be153cfe9594c21fc0fa7c9e44ff3221f59df0f3b49565e7f7e23a"   /* KW 1.2, LAA cleared */
#  define TWD_EXE_GAME     TWE_EXE_KW12
#  define TWD_EXE_ADDRS    { 0xC09AF0, 0x38 }
#  define TWD_EXE_SUBDIR2_W L"RetailExe\\1.3"                    /* the 2025 update, same executable name */
#  define TWD_GAME_TITLE2  "Kane's Wrath 1.3"
#  define TWD_EXE_SHA2     "b51431904099ceb3cb3c9fad185723f66c772419e39504e82776dadef4673c04"   /* KW 1.3, LAA cleared */
#else
#  define TWD_VERSION      TWD_TW_VERSION
#  define TWD_PRODUCT      "TWD3D12"
#  define TWD_PRODUCT_W    L"TWD3D12"
#  define TWD_ENGINE       "TWEngine"
#  define TWD_ENGINE_W     L"TWEngine"
#  define TWD_ENGINE_PROJECT "CNC3-TW_Engine_Improvements"
#  define TWD_GAME_TITLE   "Tiberium Wars 1.9"
#  define TWD_GAME_NAME    "Tiberium Wars"
#  define TWD_EXE_NAME     "cnc3game.dat"
#  define TWD_EXE_NAME_W   L"cnc3game.dat"
#  define TWD_EXE_SUBDIR   "RetailExe\\1.9"
#  define TWD_EXE_SUBDIR_W L"RetailExe\\1.9"
#  define TWD_REG_KEY_W    L"Command and Conquer 3"
#  define TWD_EXE_SHA      "fb0cb9bbe40ad429743ddabe614150514fffa9ddbde1e091a7760e9ab8c21958"   /* TW 1.9, LAA cleared */
#  define TWD_EXE_GAME     TWE_EXE_TW19
#  define TWD_EXE_ADDRS    { 0xC0CA7C, 0x38 }
#  define TWD_EXE_SUBDIR2_W L"RetailExe\\1.10"                   /* the 2025 update, same executable name */
#  define TWD_GAME_TITLE2  "Tiberium Wars 1.10"
#  define TWD_EXE_SHA2     "af568a89b6d0d4f69ec690cf1d443539cb15afe197b96ac3fc5bf0ec0a56d141"   /* TW 1.10, LAA cleared */
#endif

/* Executable identity (identity.c, same code as TWEngine's): SHA-256 of the file and the canonical
   hash with the Large Address Aware bit cleared. Only the installer uses it (hash gate). */
enum { TWE_EXE_UNKNOWN = 0, TWE_EXE_TW19 = 1, TWE_EXE_KW12 = 2, TWD_EXE_UPDATE2025 = 3 };
typedef struct { uintptr_t the_game_logic; uint32_t logic_frame_offset; } TweAddrs;
int  twe_identify_file(const WCHAR *path, char canon[65], char file[65], TweAddrs *addr);
void twe_sha256(const void *data, size_t n, uint8_t out[32]);
void twe_hex(const uint8_t *in, size_t n, char *out);
extern int  twe_exe_kind;
extern char twe_exe_sha_canon[65];
extern char twe_exe_sha_file[65];
extern TweAddrs twe_addr;

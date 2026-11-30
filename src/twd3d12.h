/* TWD3D12: shared declarations. */
#pragma once
#include <windows.h>
#include <stdint.h>

#define TWD_VERSION "1.0.0"

/* Executable identity (identity.c, same code as TWEngine's): SHA-256 of the file and the canonical
   hash with the Large Address Aware bit cleared. Only the installer uses it (hash gate). */
enum { TWE_EXE_UNKNOWN = 0, TWE_EXE_TW19 = 1 };
typedef struct { uintptr_t the_game_logic; uint32_t logic_frame_offset; } TweAddrs;
int  twe_identify_file(const WCHAR *path, char canon[65], char file[65], TweAddrs *addr);
void twe_sha256(const void *data, size_t n, uint8_t out[32]);
void twe_hex(const uint8_t *in, size_t n, char *out);
extern int  twe_exe_kind;
extern char twe_exe_sha_canon[65];
extern char twe_exe_sha_file[65];
extern TweAddrs twe_addr;

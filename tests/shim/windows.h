// cale minimale pour tester image.cpp sous Linux
#pragma once
#include <cstdint>
#include <cstdio>
#include <cwctype>
#include <string>
typedef uint32_t DWORD; typedef uint16_t WORD; typedef int32_t LONG; typedef uint8_t BYTE; typedef void* HANDLE;
typedef long FXPT2DOT30;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define BI_RGB 0
#define BI_BITFIELDS 3
#define GENERIC_READ 1
#define GENERIC_WRITE 2
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x80
union LARGE_INTEGER { long long QuadPart; };
#pragma pack(push,2)
struct BITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD r1, r2; DWORD bfOffBits; };
#pragma pack(pop)
struct BITMAPINFOHEADER { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; };
struct CIEXYZ { FXPT2DOT30 x, y, z; };
struct CIEXYZTRIPLE { int32_t c[9]; };
struct BITMAPV4HEADER { DWORD bV4Size; LONG bV4Width, bV4Height; WORD bV4Planes, bV4BitCount; DWORD bV4V4Compression, bV4SizeImage; LONG bV4XPelsPerMeter, bV4YPelsPerMeter; DWORD bV4ClrUsed, bV4ClrImportant, bV4RedMask, bV4GreenMask, bV4BlueMask, bV4AlphaMask, bV4CSType; CIEXYZTRIPLE e; DWORD g1, g2, g3; };
static_assert(sizeof(BITMAPFILEHEADER)==14 && sizeof(BITMAPINFOHEADER)==40 && sizeof(BITMAPV4HEADER)==108, "tailles");
inline std::string N(const wchar_t* w){ std::string s; for(;*w;++w) s+=(char)*w; return s; }
inline HANDLE CreateFileW(const wchar_t* p, DWORD acc, DWORD, void*, DWORD, DWORD, void*) { FILE* f=fopen(N(p).c_str(), acc==GENERIC_READ?"rb":"wb"); return f?(HANDLE)f:INVALID_HANDLE_VALUE; }
inline bool GetFileSizeEx(HANDLE h, LARGE_INTEGER* s){ FILE* f=(FILE*)h; fseek(f,0,SEEK_END); s->QuadPart=ftell(f); fseek(f,0,SEEK_SET); return true; }
inline bool ReadFile(HANDLE h, void* b, DWORD n, DWORD* r, void*){ *r=(DWORD)fread(b,1,n,(FILE*)h); return true; }
inline bool WriteFile(HANDLE h, const void* b, DWORD n, DWORD* w, void*){ *w=(DWORD)fwrite(b,1,n,(FILE*)h); return true; }
inline bool CloseHandle(HANDLE h){ fclose((FILE*)h); return true; }

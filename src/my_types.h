#pragma once

#ifndef MY_TYPES_H
#define MY_TYPES_H

#define SQ2(x,y) (x*x + y*y)
#define SQ3(x,y,z) (x*x + y*y + z*z)

#ifdef _MSC_VER

#if _MSC_VER < 1300
#define _OLD_WINDOWS
#else
#define _NEW_WINDOWS
#endif

#endif

#ifdef _WIN32
#define EXPORT __declspec( dllexport )
#define FASTCALL __fastcall
#define STDCALL __stdcall
#define MY_CDECL __cdecl
#else
#define EXPORT
#define FASTCALL __attribute__((fastcall))
#define STDCALL __attribute__((stdcall))
#define MY_CDECL __attribute__((cdecl))
#endif

#include <cstdio>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

typedef signed char i8;
typedef signed short i16;
typedef signed int i32;

typedef float f32;
typedef double f64;

#ifdef _MSC_VER
#define INLINE __inline
#else
// MSVC's __inline still emits an out-of-line copy for callers in other
// translation units. GCC's plain "inline" does not (undefined reference to
// PCGfx_EndScene, CGoldFish::NormalMode, ...), so the CMake build adds
// -fkeep-inline-functions to get the same behaviour. Clang has no such flag,
// the attribute does it there.
#ifdef __clang__
#define INLINE __attribute__((used)) inline
#else
#define INLINE inline
#endif
#endif

#ifndef _OLD_WINDOWS
#define OVERRIDE override
#else
#define OVERRIDE
#endif

// From SO: 42837863 - modified for PADDING
#define CONCAT(x, y) x##y
#define EXPAND(x, y) CONCAT(x, y)
#define PADDING(x) EXPAND(u8 pad_, __LINE__)[(x)]


#ifndef _WIN32
#define FAILED(x) ((i32)(x) < 0)

typedef struct _GUID
{
	PADDING(0x10);
} GUID;

typedef u32 HRESULT;
typedef i32 BOOL;
typedef char* LPSTR;
typedef void* LPVOID;
typedef i32 HMONITOR;

struct RECT
{};

struct tagPOINT
{
};

#define TRUE 1
#define FALSE 0


#endif

#endif


#ifndef WIN32_CRT_H
#define WIN32_CRT_H

// IMPORTANT: NO NEED TO INCLUDE THIS FILE WHEN LINKING WITH libvcruntime.lib !!!
// 21/12/2026

// Avoiding the CRT on Windows
// https://hero.handmade.network/forums/code-discussion/t/94-guide_-_how_to_avoid_c_c++_runtime_on_windows
// Essentially we have to provide some functionality the MSVC compiler uses internally
// Here are some of the things needed

// (20/12/2026)
// Works on:
// Microsoft (R) C/C++ Optimizing Compiler Version 19.50.35730 for x64
// Also:
// clang version 22.1.0 (https://github.com/llvm/llvm-project
// 4434dabb69916856b824f68a64b029c67175e532)

extern "C" int _fltused = 0;

// memset seems to be needed on older MSVC compilers, we apparently don't need to provide it
// At least at this time! Might actually be the case that we need to provide this at some point
// depending if the compiler uses it...

// Clang (on Windows at least) needs these!
#if COMPILER_LLVM
extern "C" {

#    if COMPILER_MSVC
#        pragma function(memset)
#    else
__attribute__((no_builtin("memset")))
#    endif

void*
memset(void* dest, int c, size_t count) {
    char* bytes = (char*)dest;
    while (count--) {
        *bytes++ = (char)c;
    }
    return dest;
}

#    if COMPILER_MSVC
#        pragma function(memcpy)
#    else
__attribute__((no_builtin("memcpy")))
#    endif

void*
memcpy(void* dest, const void* src, size_t count) {
    char* dest8 = (char*)dest;
    const char* src8 = (const char*)src;
    while (count--) {
        *dest8++ = *src8++;
    }
    return dest;
}

// Need to also provide this for clang on Windows
// or we can provide this to clang when building: -mno-stack-arg-probe
// That way we don't even have to provide this
//void
//__chkstk() {}
}

#endif // enable memset and memcpy

#endif // WIN32_CRT_H

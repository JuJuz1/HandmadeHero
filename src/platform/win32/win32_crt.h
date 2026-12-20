#ifndef WIN32_CRT_H
#define WIN32_CRT_H

// Avoiding the CRT on Windows
// https://hero.handmade.network/forums/code-discussion/t/94-guide_-_how_to_avoid_c_c++_runtime_on_windows
// Essentially we have to provide some functionality the MSVC compiler uses internally
// Here are some of the things needed

// Works on:
// Microsoft (R) C/C++ Optimizing Compiler Version 19.50.35730 for x64
// (20/12/2026)

extern "C" int _fltused = 0;

// memset seems to be needed on older MSVC compilers, we apparently don't need to provide it
// At least at this time! Might actually be the case that we need to provide this at some point
// depending if the compiler uses it...
#if 0
extern "C" {
#    pragma function(memset)

void*
memset(void* dest, int c, size_t count) {
    char* bytes = (char*)dest;
    while (count--) {
        *bytes++ = (char)c;
    }

    return dest;
}
}
#endif // enable memset

#endif // WIN32_CRT_H

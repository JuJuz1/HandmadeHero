#ifndef HANDMADE_H
#define HANDMADE_H

/*
    This file acts as the shared interface between the platform layer and the game code

    - It declares the functions the platform calls into the game (UpdateAndRender, etc.)
    - It declares the services the game can call back into the platform (file I/O, debug, etc.)
    - It defines shared data structures (GameMemory, Input, etc.) that both sides must agree on

    This allows the game code to be compiled separately (as a DLL) and hotreloaded without
    restarting the platform layer

    Split into handmade_platform.h which is designed to be C-compatible
*/

/*
    TODO LIST:

    ARCHITECTURE EXPLORATION
  - Collision detection?
    - Entry/exit?
    - What's the plan for robustness / shape definition?
  - Implement multiple sim regions per frame
    - Per-entity clocking
    - Sim region merging?  For multiple players?
  - Z!
    - Clean up things by using v3
    - Figure out how you go "up" and "down", and how is this rendered?

  - Debug code
    - Logging
    - Diagramming
    - (A LITTLE GUI, but only a little!) Switches / sliders / etc.

  - Audio
    - Sound effect triggers
    - Ambient sounds
    - Music
  - Asset streaming

  - Metagame / save game?
    - How do you enter "save slot"?
    - Persistent unlocks/etc.
    - Do we allow saved games?  Probably yes, just only for "pausing",
    * Continuous save for crash recovery?
  - Rudimentary world gen (no quality, just "what sorts of things" we do)
    - Placement of background things
    - Connectivity?
    - Non-overlapping?
    - Map display
      - Magnets - how they work???
  - AI
    - Rudimentary monstar behavior example
    * Pathfinding
    - AI "storage"

  * Animation, should probably lead into rendering
    - Skeletal animation
    - Particle systems

  PRODUCTION
  - Rendering
  -> GAME
    - Entity system
    - World generation
*/

#include "platform/handmade_platform.h"

/*
HANDMADE_INTERNAL:
    0: release builds
    1: developer builds

HANDMADE_DEBUG:
    0: disables assertions
    1: enables assertions
*/

// TODO: use these ASSERT(s) vs assert from <cassert>?
#if 0
#    if HANDMADE_DEBUG
// clang-format off
// clang-tidy NOLINTBEGIN
#define ASSERT(expr) if (!(expr)) { *(static_cast<int*>(nullptr)) = 0; }
// clang-format on
// clang-tidy NOLINTEND
#    else
#        define ASSERT(expr)
#    endif
#endif

// Real assert macro below instead of this null pointer garbage

#if COMPILER_MSVC
// or DebugBreak?
#    define DEBUG_BREAK() __debugbreak()
#elif COMPILER_LLVM
#    define DEBUG_BREAK() __builtin_debugtrap()
// NOT FINAL!
// GCC and some others...
//#elif defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__))
//#    define DEBUG_BREAK() __asm__ volatile("int3")
#else
// ?
//#    define DEBUG_BREAK() __builtin_trap()
#    define DEBUG_BREAK()
#endif

#if HANDMADE_DEBUG
// Need this for good output
#    include <stdio.h>
// TODO: make it so that we can put a static string inside the ASSERT as a comment?
// Probably not 100% needed as we can just place a comment nearby
// This will probably suffice, we just ignore the comment
// TODO: Doesn't work very well when printing from the game dll!
// TODO: Make this call the platform's exported print function
#    define ASSERT(expr, ...)                                                                      \
        do {                                                                                       \
            if (!(expr)) {                                                                         \
                fprintf(stderr, "%s:%d: ASSERT(%s) failed %s\n", __FILE__, __LINE__, #expr,        \
                        __func__);                                                                 \
                fflush(stderr);                                                                    \
                DEBUG_BREAK();                                                                     \
            }                                                                                      \
        } while (0)
#else
#    define ASSERT(expr)                                                                           \
        do {                                                                                       \
            (void)sizeof(!(expr));                                                                 \
        } while (0)
#endif

// This is to detect invalid paths that we should never enter, BUT shouldn't cause a crash
// TODO: probably log also
#define INVALID_CODE_PATH ASSERT(!"INVALID CODE PATH")
// clang-format off
#define INVALID_DEFAULT_CASE default: { INVALID_CODE_PATH; } break;
// clang-format on

// Defines for different meanings of static

#define INTERNAL static
#define GLOBAL static
#define LOCAL_PERSIST static
#define NOT_BOUND static // The member variable is not bound to the struct, used by Array, Vec2

#define ARRAY_COUNT(arr) (sizeof(arr) / sizeof((arr)[0]))

// Integral promotion, otherwise the value might wrap to 0 because we hit u32 max...
#define KILOBYTES(count) ((count) * 1024LL)
#define MEGABYTES(count) (KILOBYTES(count) * 1024LL)
#define GIGABYTES(count) (MEGABYTES(count) * 1024LL)
#define TERABYTES(count) (GIGABYTES(count) * 1024LL)

#define UNUSED_PARAMS(...) (void)(__VA_ARGS__)

// Returns the first if equal, same for MAX
#define MIN(a, b) (((a) <= (b)) ? (a) : (b))
#define MAX(a, b) (((a) >= (b)) ? (a) : (b))

// C++17 required
// Although on MSVC at least when compiling with an older standard like C++14, it still
// works and produces the warnings correctly. Clang warns when using an older standard!
#if __cplusplus >= 201703L
#    define NODISCARD [[nodiscard]]
#else
#    define NODISCARD
#endif

INTERNAL void
CatStrings(const char* srcA, i32 srcASize, const char* srcB, i32 srcBSize, char* dest,
           i32 destSize) {
    // Space for null terminator
    i32 total{ srcASize + srcBSize };
    if (total >= destSize) {
        total = destSize - 1;
    }

    for (i32 i{}; i < srcASize && i < total; ++i) {
        *dest++ = *srcA++;
    }

    for (i32 i{}; i < srcBSize && i < total; ++i) {
        *dest++ = *srcB++;
    }

    *dest++ = '\0';
}

NODISCARD
INTERNAL i32
StrLength(const char* str) {
    ASSERT(str);

    i32 len{};
    while (*str++) {
        len++;
    }

    return len;
}

// Very unsafe, only used for window title
INTERNAL void
AppendStr(char* dest, i32 destSize, const char* append) {
    ASSERT(dest && append);

    const i32 destLen{ StrLength(dest) };
    ASSERT(destSize > destLen);
    char* original{ dest };
    dest += destLen;

    i32 written{};
    while (*append) {
        *dest++ = *append++;
        ++written;
    }

    original[destLen + written] = '\0';
}

#endif // HANDMADE_H

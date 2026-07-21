/**
 * @file Platform.hpp
 * @brief Compile-time platform and compiler detection.
 *
 * The toolkit targets three host platforms — Windows 10/11, Linux, and macOS —
 * built with MSVC, GCC, or Clang (including Apple Clang). This header exposes a
 * single, consistent set of macros so the rest of the codebase never inspects
 * raw compiler predefines like _WIN32 or __APPLE__ directly.
 *
 * Exactly one of MTK_PLATFORM_WINDOWS / MTK_PLATFORM_LINUX / MTK_PLATFORM_MACOS
 * is defined to 1; the others are defined to 0. MTK_PLATFORM_POSIX is 1 on both
 * Linux and macOS to guard shared POSIX code (mmap, open, stat, ...).
 *
 * @copyright MIT
 */
#ifndef MTK_CORE_PLATFORM_HPP
#define MTK_CORE_PLATFORM_HPP

// ---------------------------------------------------------------------------
// Platform detection
// ---------------------------------------------------------------------------
#if defined(_WIN32)
    #define MTK_PLATFORM_WINDOWS 1
    #define MTK_PLATFORM_LINUX   0
    #define MTK_PLATFORM_MACOS   0
    #define MTK_PLATFORM_POSIX   0
    #define MTK_PLATFORM_NAME    "Windows"
#elif defined(__APPLE__)
    // __APPLE__ covers macOS, iOS, etc.; we only support desktop macOS here.
    #include <TargetConditionals.h>
    #if defined(TARGET_OS_MAC) && TARGET_OS_MAC
        #define MTK_PLATFORM_WINDOWS 0
        #define MTK_PLATFORM_LINUX   0
        #define MTK_PLATFORM_MACOS   1
        #define MTK_PLATFORM_POSIX   1
        #define MTK_PLATFORM_NAME    "macOS"
    #else
        #error "Unsupported Apple platform (only desktop macOS is supported)."
    #endif
#elif defined(__linux__)
    #define MTK_PLATFORM_WINDOWS 0
    #define MTK_PLATFORM_LINUX   1
    #define MTK_PLATFORM_MACOS   0
    #define MTK_PLATFORM_POSIX   1
    #define MTK_PLATFORM_NAME    "Linux"
#else
    #error "Unsupported platform: expected Windows, Linux, or macOS."
#endif

// ---------------------------------------------------------------------------
// Compiler detection
// ---------------------------------------------------------------------------
#if defined(_MSC_VER)
    #define MTK_COMPILER_MSVC 1
#else
    #define MTK_COMPILER_MSVC 0
#endif

#if defined(__clang__)
    #define MTK_COMPILER_CLANG 1
#else
    #define MTK_COMPILER_CLANG 0
#endif

// GCC defines __GNUC__ too, but so does Clang; distinguish real GCC.
#if defined(__GNUC__) && !defined(__clang__)
    #define MTK_COMPILER_GCC 1
#else
    #define MTK_COMPILER_GCC 0
#endif

// ---------------------------------------------------------------------------
// Force-inline helper (used in the hot parsing paths).
// ---------------------------------------------------------------------------
#if MTK_COMPILER_MSVC
    #define MTK_FORCE_INLINE __forceinline
#else
    #define MTK_FORCE_INLINE inline __attribute__((always_inline))
#endif

#endif // MTK_CORE_PLATFORM_HPP

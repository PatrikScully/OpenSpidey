#pragma once

// The game has its own heap inside one big block, so AddressSanitizer cannot
// see errors inside it. In ASan builds of the native game mem.cpp poisons
// everything that is not the payload of a live allocation. All macros are
// empty in every other build.

#ifndef ASAN_HEAP_H
#define ASAN_HEAP_H

#if defined(SPIDEY_STANDALONE) && defined(__SANITIZE_ADDRESS__)

#include <sanitizer/asan_interface.h>

// the second option stops gcc from turning the fill loops into memset calls,
// which are checked even inside a function that is not instrumented
#define HEAP_NOASAN __attribute__((no_sanitize_address, optimize("no-tree-loop-distribute-patterns")))
#define HEAP_POISON(p, n) __asan_poison_memory_region((p), (n))
#define HEAP_UNPOISON(p, n) __asan_unpoison_memory_region((p), (n))

#else

#define HEAP_NOASAN
#define HEAP_POISON(p, n)
#define HEAP_UNPOISON(p, n)

#endif

#endif

#define _GNU_SOURCE
#include "lib/io/posix_own/tests/stack_kit.h"

#include <string.h>
#include <ucontext.h>

static ucontext_t place;

__attribute__((noinline)) static volatile uintptr_t *below(size_t words) {
    volatile uintptr_t *lowest = NULL;
    uintptr_t from = 0;
    if (getcontext(&place) != 0) return NULL;
    from = (uintptr_t)place.uc_mcontext.gregs[REG_RSP] - words * sizeof from;
    memcpy(&lowest, &from, sizeof from);
    return lowest;
}

__attribute__((noinline)) void stack_kit_paint(uintptr_t word, size_t words) {
    volatile uintptr_t *lowest = below(words);
    for (size_t index = 0; lowest != NULL && index < words; index++) lowest[index] = word;
}

__attribute__((noinline)) size_t stack_kit_left(uintptr_t word) {
    const volatile uintptr_t *lowest = below(STACK_KIT_WORDS);
    size_t left = 0;
    for (size_t index = 0; lowest != NULL && index < STACK_KIT_WORDS; index++) left += lowest[index] == word;
    return left;
}

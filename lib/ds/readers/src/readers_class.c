#include <stdbool.h>

#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/src/readers_internal.h"

static bool is_unclear(readers_word word) {
    return word != READERS_NO && word != READERS_YES;
}

static bool guards_are_harmless(readers_guards guards) {
    return guards == READERS_GUARDS_UNTOUCHED || guards == READERS_GUARDS_EQUAL;
}

static bool guards_are_unclear(readers_guards guards) {
    return !guards_are_harmless(guards) && guards != READERS_GUARDS_TIGHTER && guards != READERS_GUARDS_LOOSER;
}

static bool is_third(const readers_change *facts) {
    if (facts->guards == READERS_GUARDS_LOOSER) return true;
    return facts->money == READERS_YES || facts->sign_in == READERS_YES || facts->deleting == READERS_YES;
}

static bool is_second(const readers_change *facts) {
    if (facts->code_modules > 1 || !guards_are_harmless(facts->guards)) return true;
    return facts->behaviour != READERS_NO || facts->contract != READERS_NO || facts->expectation != READERS_NO;
}

static bool is_lifted(const readers_change *facts) {
    if (guards_are_unclear(facts->guards)) return true;
    return is_unclear(facts->money) || is_unclear(facts->sign_in) || is_unclear(facts->deleting);
}

readers_class readers_class_of(const readers_change *facts) {
    if (is_third(facts)) return READERS_CLASS_3;
    if (is_second(facts)) return is_lifted(facts) ? READERS_CLASS_3 : READERS_CLASS_2;
    return is_lifted(facts) ? READERS_CLASS_2 : READERS_CLASS_1;
}

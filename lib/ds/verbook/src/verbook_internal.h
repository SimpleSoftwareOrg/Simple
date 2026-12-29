#ifndef LIB_DS_VERBOOK_SRC_VERBOOK_INTERNAL_H
#define LIB_DS_VERBOOK_SRC_VERBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/verbook.h"

enum {
    VERBOOK_SET_WAITING = 1 << VERBOOK_WAITING,
    VERBOOK_SET_CURRENT = 1 << VERBOOK_CURRENT,
    VERBOOK_SET_EARLIER = 1 << VERBOOK_EARLIER,
    VERBOOK_SET_TAKEN_BACK = 1 << VERBOOK_TAKEN_BACK,
    VERBOOK_SET_REMEMBERED = 1 << VERBOOK_REMEMBERED,
    VERBOOK_SET_BARRED = 1 << VERBOOK_BARRED,
    VERBOOK_SET_LAST = VERBOOK_SET_EARLIER | VERBOOK_SET_TAKEN_BACK,
    VERBOOK_SET_LEFT = VERBOOK_SET_TAKEN_BACK | VERBOOK_SET_REMEMBERED,
    VERBOOK_SET_KEPT = VERBOOK_SET_WAITING | VERBOOK_SET_CURRENT | VERBOOK_SET_LAST,
    VERBOOK_SET_NOT_WAITING = VERBOOK_SET_CURRENT | VERBOOK_SET_LAST | VERBOOK_SET_REMEMBERED | VERBOOK_SET_BARRED,
    VERBOOK_FREEZERS = 3
};

__attribute__((warn_unused_result)) bool verbook_is_in(const verbook_row *row, uint32_t states);
__attribute__((warn_unused_result)) bool verbook_same(const verbook_digest *left, const verbook_digest *right);
__attribute__((warn_unused_result)) uint32_t verbook_place(const verbook *book, const verbook_digest *digest, uint32_t states);
__attribute__((warn_unused_result)) uint32_t verbook_place_of_state(const verbook *book, uint32_t states);
__attribute__((warn_unused_result)) uint32_t verbook_count_of(const verbook *book, uint32_t states);
void verbook_remove(verbook *book, uint32_t place);
void verbook_forget(verbook *book, const verbook_digest *digest, uint32_t states);

__attribute__((warn_unused_result)) bool verbook_is_reason(core_str_t reason);
__attribute__((warn_unused_result)) bool verbook_has_a_time(uint64_t now_s);
__attribute__((warn_unused_result)) bool verbook_is_quiet(const verbook_setup *setup, uint64_t now_s);
__attribute__((warn_unused_result)) verbook_rc verbook_frozen(const verbook *book, const verbook_setup *setup, uint64_t now_s, bool in_spite_of);

__attribute__((warn_unused_result)) bool verbook_is_valid(const verbook *book);

#endif

#ifndef LIB_DS_FAULTBOOK_SRC_FAULTBOOK_INTERNAL_H
#define LIB_DS_FAULTBOOK_SRC_FAULTBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"

__attribute__((warn_unused_result)) faultbook_fault *faultbook_row(faultbook *book, uint64_t fault);
__attribute__((warn_unused_result)) bool faultbook_same_item(faultbook_item left, faultbook_item right);
__attribute__((warn_unused_result)) const faultbook_fault *faultbook_follow(const faultbook *book, uint64_t fault);
__attribute__((warn_unused_result)) bool faultbook_is_over(const faultbook_fault *row);
__attribute__((warn_unused_result)) faultbook_rc faultbook_must_be_held(const faultbook_fault *row);
void faultbook_drop_answer(faultbook_fault *row, faultbook_control control);
__attribute__((warn_unused_result)) faultbook_member faultbook_first_of(const faultbook *book, uint64_t kind);
void faultbook_leave_kind(faultbook *book, const faultbook_fault *row);
void faultbook_leave_book(faultbook *book, const faultbook_fault *row);
__attribute__((warn_unused_result)) bool faultbook_counts_for(const faultbook_fault *row, uint64_t kind);
__attribute__((warn_unused_result)) faultbook_member faultbook_member_of(const faultbook_fault *row);
__attribute__((warn_unused_result)) bool faultbook_has_room_to_sweep(const faultbook *book, const faultbook_fault *row, uint64_t kind);
__attribute__((warn_unused_result)) faultbook_rc faultbook_want_sweeps(faultbook *book, const faultbook_fault *row);
__attribute__((warn_unused_result)) faultbook_rc faultbook_enter(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_name_kind(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_choose(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_prove(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_excuse(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_close(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_open_again(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_double(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_none(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_wait(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_go(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_end_work(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_go_back(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_ask_sweep(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_end_sweep(faultbook *book, const faultbook_fact *fact);

#endif

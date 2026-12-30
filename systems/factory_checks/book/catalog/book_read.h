#ifndef SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_BOOK_READ_H
#define SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_BOOK_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_checks/book/catalog/book_records.h"

typedef struct book_move {
    uint8_t why;
    uint8_t from;
    uint8_t to_state;
    uint8_t by_whom;
} book_move;

__attribute__((warn_unused_result)) bool book_move_allowed(const book_move *move);
__attribute__((warn_unused_result)) bool book_group_protected(uint8_t group);
__attribute__((warn_unused_result)) uint8_t book_state_listed(const book_known *known);
__attribute__((warn_unused_result)) uint32_t book_part_lines(uint8_t what);

__attribute__((warn_unused_result)) bool book_known_sound(const book_known *known, ev_bytes name);
__attribute__((warn_unused_result)) bool book_counted_sound(const book_counted *counted, ev_bytes rows);
__attribute__((warn_unused_result)) bool book_missed_sound(const book_missed *missed);
__attribute__((warn_unused_result)) bool book_moved_sound(const book_moved *moved);
__attribute__((warn_unused_result)) bool book_noisy_sound(const book_noisy *noisy);
__attribute__((warn_unused_result)) bool book_stage_set_sound(const book_stage_set *stage);
__attribute__((warn_unused_result)) bool book_corner_sound(const book_corner *corner, ev_bytes path);
__attribute__((warn_unused_result)) bool book_gone_sound(const book_gone *gone, ev_bytes rows);
__attribute__((warn_unused_result)) bool book_handed_sound(const book_handed *handed);
__attribute__((warn_unused_result)) bool book_part_taken_sound(const book_part_taken *part);
__attribute__((warn_unused_result)) bool book_list_answered_sound(const book_list_answered *answered);
__attribute__((warn_unused_result)) bool book_looked_sound(const book_looked *looked, ev_bytes rows);

#endif

#ifndef LIB_DS_GOODLINE_SRC_GOODLINE_INTERNAL_H
#define LIB_DS_GOODLINE_SRC_GOODLINE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"

__attribute__((warn_unused_result)) uint32_t goodline_oldest_rank(const goodline *line);
__attribute__((warn_unused_result)) uint32_t goodline_rank(const goodline *line, uint32_t landing);
__attribute__((warn_unused_result)) const goodline_landing *goodline_at(const goodline *line, uint32_t rank);
__attribute__((warn_unused_result)) goodline_landing *goodline_row(goodline *line, uint32_t landing);
__attribute__((warn_unused_result)) bool goodline_same_tree(const uint8_t *left, const uint8_t *right);
__attribute__((warn_unused_result)) uint32_t goodline_farthest(const goodline *line);
__attribute__((warn_unused_result)) uint32_t goodline_mark_index(const goodline *line, uint32_t check);
__attribute__((warn_unused_result)) uint32_t goodline_newest_red(const goodline *line, uint32_t index);
__attribute__((warn_unused_result)) uint32_t goodline_newest_built(const goodline *line);
void goodline_ask(goodline *line, uint32_t index, uint32_t asked);
void goodline_ask_again(goodline *line, uint32_t index);
void goodline_lose_green(goodline *line, uint32_t index, uint32_t landing);
void goodline_green_again(goodline *line, uint32_t index, uint32_t green, uint32_t from);
__attribute__((warn_unused_result)) bool goodline_good_passed(const goodline *line, uint32_t index, uint32_t landing);
void goodline_begin_at_good(goodline *line, uint32_t old_good);
void goodline_forget(goodline *line, uint32_t index);
void goodline_settle(goodline *line);
__attribute__((warn_unused_result)) uint32_t goodline_place_of(const goodline *line, uint32_t check);
__attribute__((warn_unused_result)) bool goodline_has_name(const goodline_landing *row, uint32_t place);
void goodline_hold(goodline *line, goodline_landing *row, uint32_t check);
__attribute__((warn_unused_result)) goodline_rc goodline_land(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_move_latest(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_move_good(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_end_build(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_mark_check(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_end_mark(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) goodline_rc goodline_clear_red(goodline *line, const goodline_fact *fact);

#endif

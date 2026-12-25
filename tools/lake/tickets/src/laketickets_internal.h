#ifndef TOOLS_LAKE_TICKETS_SRC_LAKETICKETS_INTERNAL_H
#define TOOLS_LAKE_TICKETS_SRC_LAKETICKETS_INTERNAL_H

#include "tools/lake/tickets/laketickets.h"

int laketickets_compare_bytes(core_str_t left, core_str_t right);
bool laketickets_same_lower(core_str_t left, core_str_t right);
bool laketickets_is_member(const laketickets_book *book, core_str_t login);
uint32_t laketickets_project_of(const laketickets_book *book, uint32_t own, core_str_t repository);
uint32_t laketickets_find(const laketickets_book *book, uint32_t project, uint32_t number);
bool laketickets_is_closed(const laketickets_book *book, uint32_t project, uint32_t number);
laketickets_state laketickets_state_of(const laketickets_book *book, uint32_t project, uint32_t number);
bool laketickets_keep_closed(laketickets_book *book, uint32_t project, uint32_t number);
bool laketickets_keep_row(laketickets_book *book, const laketickets_row *row);

void laketickets_clean_title(laketickets_row *row, core_str_t title);
void laketickets_take_body(laketickets_book *book, core_str_t body, bool overlong);

void laketickets_find_ring(laketickets_book *book, uint32_t start);
void laketickets_find_parent_ring(laketickets_book *book, uint32_t start);
void laketickets_judge(const laketickets_book *book, laketickets_row *row);

#endif

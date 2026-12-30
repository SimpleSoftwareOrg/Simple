#ifndef TOOLS_LAKE_TICKETS_TESTS_LAKETICKETS_KIT_H
#define TOOLS_LAKE_TICKETS_TESTS_LAKETICKETS_KIT_H

#include "tools/lake/tickets/laketickets.h"

extern const char laketickets_kit_work[];

typedef struct laketickets_kit_slice {
    core_str_t text;
    size_t pos;
    size_t step;
} laketickets_kit_slice;

size_t laketickets_kit_feed(void *context, char *place, size_t room);
laketickets_code laketickets_kit_read_text(laketickets_book *book, uint32_t project, core_str_t text, size_t step);
uint32_t laketickets_kit_place(const laketickets_book *book, const char *name);

void laketickets_kit_begin(void);
void laketickets_kit_ticket(uint32_t number, const char *state, const char *body);
void laketickets_kit_titled(uint32_t number, const char *title, const char *body);
void laketickets_kit_raw(const char *element);
void laketickets_kit_broken(void);
void laketickets_kit_json(bool from_behind, core_buf_t *lines);
const char *laketickets_kit_said(bool from_behind);
laketickets_book *laketickets_kit_book(void);

#endif

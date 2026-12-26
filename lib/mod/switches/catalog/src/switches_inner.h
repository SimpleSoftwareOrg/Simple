#ifndef LIB_MOD_SWITCHES_CATALOG_SRC_SWITCHES_INNER_H
#define LIB_MOD_SWITCHES_CATALOG_SRC_SWITCHES_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/switches/catalog/switches_book.h"

uint32_t switches_held(const switches_book *book);
uint32_t switches_place(const switches_book *book, core_str_t name);
core_str_t switches_name_of(const switches_row *row);
core_str_t switches_about_of(const switches_row *row);
bool switches_fully_on(const switches_entry *entry);
bool switches_days_passed(int64_t since_us, int64_t now_us, uint32_t days);

#endif

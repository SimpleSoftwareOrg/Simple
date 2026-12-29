#ifndef LIB_MOD_SCREENBOOK_CATALOG_SRC_SCREENBOOK_INNER_H
#define LIB_MOD_SCREENBOOK_CATALOG_SRC_SCREENBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"

__attribute__((warn_unused_result)) uint32_t screenbook_place_of(const screenbook_book *book, const screenbook_name *name);
__attribute__((warn_unused_result)) uint32_t screenbook_version_place(const screenbook_book *book, uint32_t number);
__attribute__((warn_unused_result)) screenbook_found screenbook_found_at(const screenbook_book *book, uint32_t place);

#endif

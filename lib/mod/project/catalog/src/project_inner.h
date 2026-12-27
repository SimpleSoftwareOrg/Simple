#ifndef LIB_MOD_PROJECT_CATALOG_SRC_PROJECT_INNER_H
#define LIB_MOD_PROJECT_CATALOG_SRC_PROJECT_INNER_H

#include "lib/mod/project/catalog/project_book.h"

bool project_same_word(core_str_t first, core_str_t second);
uint32_t project_count(const project_book *book);

#endif

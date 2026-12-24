#ifndef LIB_MOD_CONSENTBOOK_CATALOG_SRC_CONSENTBOOK_INNER_H
#define LIB_MOD_CONSENTBOOK_CATALOG_SRC_CONSENTBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/consentbook/catalog/consentbook_book.h"

bool consentbook_person_known(const consentbook_person *person);
uint32_t consentbook_place(const consentbook_book *book, const consentbook_person *person);
void consentbook_put_language(char *kept, const char *given);

#endif

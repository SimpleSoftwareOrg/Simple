#ifndef LIB_MOD_CONSENTBOOK_CATALOG_SRC_CONSENTBOOK_INNER_H
#define LIB_MOD_CONSENTBOOK_CATALOG_SRC_CONSENTBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/consentbook/catalog/consentbook_book.h"

__attribute__((warn_unused_result)) bool consentbook_is_language(const char *signs);
__attribute__((warn_unused_result)) bool consentbook_same_words(const consentbook_answer *given, core_str_t answered, const uint8_t *text, core_str_t in_force);
__attribute__((warn_unused_result)) bool consentbook_person_known(const consentbook_person *person);
__attribute__((warn_unused_result)) uint32_t consentbook_place(const consentbook_book *book, const consentbook_person *person);
void consentbook_put_language(char *kept, const char *given);

#endif

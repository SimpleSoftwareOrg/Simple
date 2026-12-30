#ifndef LIB_VIEW_PAGEADDRESS_TESTS_KIT_H
#define LIB_VIEW_PAGEADDRESS_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/pageaddress/pageaddress.h"

enum { ADDRESS_KIT_FORMS = 64, ADDRESS_KIT_TEXT_BYTES = 512 };

typedef struct address_kit_form {
    pageaddress_row row;
    const char *sample;
} address_kit_form;

extern const address_kit_form address_kit_forms[ADDRESS_KIT_FORMS];

__attribute__((warn_unused_result)) const pageaddress_row *address_kit_table(void);
__attribute__((warn_unused_result)) bool address_kit_reads(const char *text, pageaddress *address);
__attribute__((warn_unused_result)) const char *address_kit_row_of(const char *text);
__attribute__((warn_unused_result)) bool address_kit_round_trip(const char *text);
__attribute__((warn_unused_result)) bool address_kit_value_is(core_str_t value, const char *wanted);

#endif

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

const pageaddress_row *address_kit_table(void);
bool address_kit_reads(const char *text, pageaddress *address);
const char *address_kit_row_of(const char *text);
bool address_kit_round_trip(const char *text);
bool address_kit_value_is(core_str_t value, const char *wanted);

#endif

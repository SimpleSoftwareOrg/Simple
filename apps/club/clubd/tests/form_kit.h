#ifndef APPS_CLUB_CLUBD_TESTS_FORM_KIT_H
#define APPS_CLUB_CLUBD_TESTS_FORM_KIT_H

#include "apps/club/clubd/tests/page_kit.h"
#include "lib/drv/rootapp/rootapp.h"

enum { FORM_KIT_LOOKS = 18, FORM_KIT_CALLS = 6 };

typedef struct form_kit_run {
    page_kit_record record;
    uint8_t looks[FORM_KIT_LOOKS][SHA256_BYTES];
    size_t look_bytes[FORM_KIT_LOOKS];
    uint16_t status[FORM_KIT_LOOKS];
    uint8_t answers[FORM_KIT_CALLS][SHA256_BYTES];
    size_t allowed;
} form_kit_run;

__attribute__((warn_unused_result)) const char *form_kit_take(form_kit_run *run, const root_config *config);
__attribute__((warn_unused_result)) const char *form_kit_seat(rootapp *into, const rootapp_export *exported);
__attribute__((warn_unused_result)) const char *form_kit_seat_in(rootapp *into, const rootapp_export *exported, size_t place);
__attribute__((warn_unused_result)) const char *form_kit_same(const form_kit_run *linked, const form_kit_run *other);

#endif

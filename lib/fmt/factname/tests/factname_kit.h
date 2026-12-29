#ifndef LIB_FMT_FACTNAME_TESTS_FACTNAME_KIT_H
#define LIB_FMT_FACTNAME_TESTS_FACTNAME_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/factname/factname.h"

enum { FACTNAME_KIT_EVENTS = 3, FACTNAME_KIT_NAMES = 7, FACTNAME_KIT_HEX_BYTES = 65 };

typedef struct factname_kit_name {
    const char *text;
    const char *key;
    factname_run run;
} factname_kit_name;

extern const factname_kit_name factname_kit_names[FACTNAME_KIT_NAMES];

void factname_kit_event_text(char text[FACTNAME_TEXT_BYTES], const factname_event *event);
void factname_kit_run_text(char text[FACTNAME_TEXT_BYTES], const factname_run *run);
__attribute__((warn_unused_result)) bool factname_kit_event_good(const factname_event *event);
__attribute__((warn_unused_result)) bool factname_kit_run_good(const factname_run *run);
__attribute__((warn_unused_result)) bool factname_kit_event_same(const factname_event *left, const factname_event *right);
__attribute__((warn_unused_result)) bool factname_kit_run_same(const factname_run *left, const factname_run *right);
__attribute__((warn_unused_result)) bool factname_kit_event_refused(core_str_t text);
__attribute__((warn_unused_result)) bool factname_kit_run_refused(core_str_t text);
void factname_kit_hex(char text[FACTNAME_KIT_HEX_BYTES], const uint8_t key[FACTNAME_KEY_BYTES]);

#endif

#ifndef SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_TESTS_FROM_MACHINES_KIT_H
#define SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_TESTS_FROM_MACHINES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/notices/foryou/from_machines/from_machines.h"

typedef struct from_machines_view {
    notice_raise raise;
    notice_over over;
    char title[NOTICE_TITLE_MOST + 1];
    char words[NOTICE_WORDS_MOST + 1];
    char choices[NOTICE_CHOICES_BYTES_MOST + 1];
    size_t title_len;
    size_t words_len;
    size_t choices_len;
} from_machines_view;

__attribute__((warn_unused_result)) from_machines_meta from_machines_kit_meta(uint64_t source);
void from_machines_kit_out(from_machines_out *out, uint8_t *bytes, size_t capacity);
__attribute__((warn_unused_result)) bool from_machines_kit_clean_text(const char *text, size_t length);
__attribute__((warn_unused_result)) bool from_machines_kit_read_raise(const from_machines_out *out, from_machines_view *view);
__attribute__((warn_unused_result)) bool from_machines_kit_read_over(const from_machines_out *out, from_machines_view *view);
__attribute__((warn_unused_result)) bool from_machines_kit_contains(const char *hay, const char *needle);
void from_machines_kit_hex(const uint8_t subject[NOTICE_SUBJECT_BYTES], char out[NOTICE_SUBJECT_BYTES * 2 + 1]);

#endif

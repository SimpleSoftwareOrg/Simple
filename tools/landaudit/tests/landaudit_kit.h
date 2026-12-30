#ifndef TOOLS_LANDAUDIT_TESTS_LANDAUDIT_KIT_H
#define TOOLS_LANDAUDIT_TESTS_LANDAUDIT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/landaudit/landaudit.h"

enum { LANDAUDIT_KIT_OUT_BYTES = 262144 };

typedef struct landaudit_kit_capture {
    char bytes[LANDAUDIT_KIT_OUT_BYTES];
    size_t used;
    bool fail_on_write;
} landaudit_kit_capture;

typedef struct landaudit_kit_commit_spec {
    uint32_t landing;
    uint32_t place;
    uint32_t total;
    uint64_t time_s;
    uint32_t tree_num;
    uint32_t question_num;
    uint32_t takes_back;
} landaudit_kit_commit_spec;

typedef struct landaudit_kit_record_spec {
    uint32_t landing;
    uint64_t offered_s;
    uint64_t landed_s;
    uint64_t good_s;
    uint32_t tree_num;
    uint32_t question_num;
    uint32_t takes_back;
    landaudit_undo_kind undo_kind;
    bool has_read_after;
    uint64_t read_after_s;
} landaudit_kit_record_spec;

void landaudit_kit_require(bool condition, const char *label);
void landaudit_kit_fill_hex(char out[LANDAUDIT_HEX_ID + 1], char fill, uint32_t number);
void landaudit_kit_fill_question(char out[LANDAUDIT_HEX_QUESTION + 1], uint32_t number);
void landaudit_kit_add_commit(landaudit_state *state, const landaudit_kit_commit_spec *spec);
void landaudit_kit_add_raw_commit(landaudit_state *state, uint64_t time_s, uint32_t commit_num, landmark_fault fault);
void landaudit_kit_add_record(landaudit_state *state, const landaudit_kit_record_spec *spec);
void landaudit_kit_add_long_record(landaudit_state *state, const landaudit_kit_record_spec *spec, uint32_t total);
bool landaudit_kit_compare(landaudit_state *state);
void landaudit_kit_append_record_line(core_buf_t *buf, const landaudit_record *rec);
bool landaudit_kit_writer(void *context, const char *text, size_t length);
uint32_t landaudit_kit_count_kind(const landaudit_state *state, landaudit_finding_kind kind);
bool landaudit_kit_has_text(core_str_t text, const char *needle);

#endif

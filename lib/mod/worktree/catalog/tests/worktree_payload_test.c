#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 62000 };

typedef struct least_case {
    const ev_entry *entry;
    const void *fixed;
    uint32_t bytes;
} least_case;

typedef struct field_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t width;
    uint64_t lowest;
    uint64_t highest;
} field_case;

typedef struct spare_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t count;
} spare_case;

typedef struct part_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t lowest;
    uint32_t highest;
} part_case;

static unsigned char payload[ROOM];

static const worktree_version_read least_version_read = {.project = 1, .id_bytes = WORKTREE_ID_BYTES_SHORT, .digest_form = 1};
static const worktree_opened least_opened = {.version = 1, .project = 1, .caller = 1};
static const worktree_scope_asked least_scope_asked = {.workspace = 1, .what = 1};
static const worktree_scope_changed least_scope_changed = {.workspace = 1, .request = 1, .what = 1};
static const worktree_edited least_edited = {.workspace = 1, .edit = 1, .path_bytes = 1, .piece = 1, .made_by = 1};
static const worktree_row_said least_row_said = {.workspace = 1, .edit = 1, .row = 1, .path_bytes = 1, .piece = 1, .kind = 1, .state = 1};
static const worktree_moved least_moved = {.workspace = 1, .from_version = 1, .to_version = 1, .edit = 1};
static const worktree_edit_judged least_edit_judged = {.workspace = 1, .edit = 1, .result = 1};
static const worktree_fitted least_fitted = {.workspace = 1, .version = 1, .wanted = 1, .result = 1};
static const worktree_called least_called = {.workspace = 1, .number = 1, .command_bytes = 1, .text_bytes = 1};
static const worktree_answered least_answered = {.workspace = 1, .call = 1, .end = 1};
static const worktree_done_said least_done_said = {.workspace = 1};
static const worktree_offered least_offered = {.workspace = 1, .done = 1, .result = 1};
static const worktree_line_seen least_line_seen = {.version = 1, .project = 1, .line = 1, .source = 1};
static const worktree_closed least_closed = {.workspace = 1, .how = 1};
static const worktree_quiet least_quiet = {.workspace = 1, .since_us = 1, .state = 1};
static const worktree_stopped least_stopped = {.workspace = 1, .what = 1, .state = 1};

static const least_case least[] = {
    {&worktree_version_read_entry, &least_version_read, 120},
    {&worktree_opened_entry, &least_opened, 72},
    {&worktree_scope_asked_entry, &least_scope_asked, 64},
    {&worktree_scope_changed_entry, &least_scope_changed, 56},
    {&worktree_edited_entry, &least_edited, 185},
    {&worktree_row_said_entry, &least_row_said, 81},
    {&worktree_moved_entry, &least_moved, 96},
    {&worktree_edit_judged_entry, &least_edit_judged, 80},
    {&worktree_fitted_entry, &least_fitted, 80},
    {&worktree_called_entry, &least_called, 113},
    {&worktree_answered_entry, &least_answered, 88},
    {&worktree_done_said_entry, &least_done_said, 32},
    {&worktree_offered_entry, &least_offered, 72},
    {&worktree_line_seen_entry, &least_line_seen, 32},
    {&worktree_closed_entry, &least_closed, 40},
    {&worktree_quiet_entry, &least_quiet, 24},
    {&worktree_stopped_entry, &least_stopped, 56},
};

static const field_case field_cases[] = {
    {&worktree_version_read_entry, 0, 8, 0, INT64_MAX},
    {&worktree_version_read_entry, 8, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 39, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 40, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 71, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 72, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 103, 1, 0, UINT8_MAX},
    {&worktree_version_read_entry, 104, 4, 1, UINT32_MAX},
    {&worktree_version_read_entry, 108, 4, 0, 65536},
    {&worktree_version_read_entry, 112, 1, 20, 32},
    {&worktree_version_read_entry, 113, 1, 1, 255},
    {&worktree_version_read_entry, 114, 1, 0, 255},
    {&worktree_opened_entry, 0, 8, 1, INT64_MAX},
    {&worktree_opened_entry, 8, 8, 0, INT64_MAX},
    {&worktree_opened_entry, 16, 8, 0, INT64_MAX},
    {&worktree_opened_entry, 24, 8, 0, INT64_MAX},
    {&worktree_opened_entry, 32, 4, 0, UINT32_MAX},
    {&worktree_opened_entry, 36, 4, 0, UINT32_MAX},
    {&worktree_opened_entry, 40, 8, 0, UINT64_MAX},
    {&worktree_opened_entry, 48, 4, 1, UINT32_MAX},
    {&worktree_opened_entry, 52, 4, 0, UINT32_MAX},
    {&worktree_opened_entry, 60, 1, 0, 16},
    {&worktree_opened_entry, 61, 1, 0, 64},
    {&worktree_opened_entry, 62, 1, 0, 2},
    {&worktree_opened_entry, 63, 1, 0, 2},
    {&worktree_opened_entry, 64, 1, 1, 2},
    {&worktree_opened_entry, 65, 1, 0, 2},
    {&worktree_opened_entry, 66, 1, 0, 1},
    {&worktree_opened_entry, 68, 4, 0, UINT32_MAX},
    {&worktree_scope_asked_entry, 0, 8, 1, INT64_MAX},
    {&worktree_scope_asked_entry, 8, 8, 0, INT64_MAX},
    {&worktree_scope_asked_entry, 16, 8, 0, INT64_MAX},
    {&worktree_scope_asked_entry, 24, 8, 0, INT64_MAX},
    {&worktree_scope_asked_entry, 32, 8, 0, UINT64_MAX},
    {&worktree_scope_asked_entry, 40, 8, 0, INT64_MAX},
    {&worktree_scope_asked_entry, 48, 4, 0, UINT32_MAX},
    {&worktree_scope_asked_entry, 54, 1, 0, 16},
    {&worktree_scope_asked_entry, 55, 1, 1, 5},
    {&worktree_scope_asked_entry, 56, 1, 0, 1},
    {&worktree_scope_changed_entry, 0, 8, 1, INT64_MAX},
    {&worktree_scope_changed_entry, 8, 8, 1, INT64_MAX},
    {&worktree_scope_changed_entry, 16, 8, 0, INT64_MAX},
    {&worktree_scope_changed_entry, 24, 8, 0, UINT64_MAX},
    {&worktree_scope_changed_entry, 32, 8, 0, INT64_MAX},
    {&worktree_scope_changed_entry, 40, 4, 0, UINT32_MAX},
    {&worktree_scope_changed_entry, 46, 1, 0, 16},
    {&worktree_scope_changed_entry, 47, 1, 0, 16},
    {&worktree_scope_changed_entry, 48, 1, 1, 5},
    {&worktree_scope_changed_entry, 49, 1, 0, 18},
    {&worktree_scope_changed_entry, 50, 1, 0, 16},
    {&worktree_edited_entry, 0, 8, 1, INT64_MAX},
    {&worktree_edited_entry, 8, 8, 1, INT64_MAX},
    {&worktree_edited_entry, 16, 8, 0, INT64_MAX},
    {&worktree_edited_entry, 24, 4, 0, 16777216},
    {&worktree_edited_entry, 28, 4, 0, 16777216},
    {&worktree_edited_entry, 32, 4, 0, 16777216},
    {&worktree_edited_entry, 36, 4, 0, 16777216},
    {&worktree_edited_entry, 40, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 71, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 72, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 103, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 104, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 135, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 136, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 167, 1, 0, UINT8_MAX},
    {&worktree_edited_entry, 172, 2, 1, 4096},
    {&worktree_edited_entry, 174, 1, 0, 1},
    {&worktree_edited_entry, 175, 1, 0, 4},
    {&worktree_edited_entry, 176, 1, 0, 4},
    {&worktree_edited_entry, 177, 1, 1, 4},
    {&worktree_edited_entry, 179, 1, 0, 1},
    {&worktree_edited_entry, 180, 1, 0, 1},
    {&worktree_row_said_entry, 0, 8, 1, INT64_MAX},
    {&worktree_row_said_entry, 8, 8, 1, INT64_MAX},
    {&worktree_row_said_entry, 16, 8, 0, INT64_MAX},
    {&worktree_row_said_entry, 24, 1, 0, UINT8_MAX},
    {&worktree_row_said_entry, 55, 1, 0, UINT8_MAX},
    {&worktree_row_said_entry, 56, 4, 1, UINT32_MAX},
    {&worktree_row_said_entry, 68, 2, 1, 4096},
    {&worktree_row_said_entry, 70, 1, 0, 1},
    {&worktree_row_said_entry, 71, 1, 1, 4},
    {&worktree_row_said_entry, 72, 1, 1, 4},
    {&worktree_row_said_entry, 73, 1, 0, 8},
    {&worktree_row_said_entry, 75, 1, 0, 1},
    {&worktree_moved_entry, 0, 8, 1, INT64_MAX},
    {&worktree_moved_entry, 8, 8, 1, INT64_MAX},
    {&worktree_moved_entry, 16, 8, 1, INT64_MAX},
    {&worktree_moved_entry, 24, 8, 1, INT64_MAX},
    {&worktree_moved_entry, 32, 8, 0, INT64_MAX},
    {&worktree_moved_entry, 40, 1, 0, UINT8_MAX},
    {&worktree_moved_entry, 71, 1, 0, UINT8_MAX},
    {&worktree_moved_entry, 72, 4, 0, 65536},
    {&worktree_moved_entry, 76, 4, 0, 65536},
    {&worktree_moved_entry, 80, 4, 0, 65536},
    {&worktree_moved_entry, 84, 2, 0, 4096},
    {&worktree_moved_entry, 86, 1, 0, 16},
    {&worktree_moved_entry, 87, 1, 0, 2},
    {&worktree_moved_entry, 88, 4, 0, 65536},
    {&worktree_edit_judged_entry, 0, 8, 1, INT64_MAX},
    {&worktree_edit_judged_entry, 8, 8, 1, INT64_MAX},
    {&worktree_edit_judged_entry, 16, 8, 0, INT64_MAX},
    {&worktree_edit_judged_entry, 24, 8, 0, INT64_MAX},
    {&worktree_edit_judged_entry, 32, 1, 0, UINT8_MAX},
    {&worktree_edit_judged_entry, 63, 1, 0, UINT8_MAX},
    {&worktree_edit_judged_entry, 64, 4, 0, 65536},
    {&worktree_edit_judged_entry, 68, 2, 0, 256},
    {&worktree_edit_judged_entry, 70, 2, 0, 4096},
    {&worktree_edit_judged_entry, 72, 1, 1, 2},
    {&worktree_edit_judged_entry, 73, 1, 0, 11},
    {&worktree_edit_judged_entry, 74, 1, 0, 1},
    {&worktree_fitted_entry, 0, 8, 1, INT64_MAX},
    {&worktree_fitted_entry, 8, 8, 0, INT64_MAX},
    {&worktree_fitted_entry, 16, 8, 1, INT64_MAX},
    {&worktree_fitted_entry, 24, 8, 1, INT64_MAX},
    {&worktree_fitted_entry, 32, 1, 0, UINT8_MAX},
    {&worktree_fitted_entry, 63, 1, 0, UINT8_MAX},
    {&worktree_fitted_entry, 64, 4, 0, 65536},
    {&worktree_fitted_entry, 70, 1, 0, 16},
    {&worktree_fitted_entry, 71, 1, 1, 3},
    {&worktree_fitted_entry, 72, 1, 0, 16},
    {&worktree_fitted_entry, 73, 1, 0, 4},
    {&worktree_called_entry, 0, 8, 1, INT64_MAX},
    {&worktree_called_entry, 8, 8, 1, INT64_MAX},
    {&worktree_called_entry, 16, 8, 0, INT64_MAX},
    {&worktree_called_entry, 24, 1, 0, UINT8_MAX},
    {&worktree_called_entry, 55, 1, 0, UINT8_MAX},
    {&worktree_called_entry, 56, 1, 0, UINT8_MAX},
    {&worktree_called_entry, 87, 1, 0, UINT8_MAX},
    {&worktree_called_entry, 88, 4, 1, 65536},
    {&worktree_called_entry, 92, 4, 0, 8388608},
    {&worktree_called_entry, 96, 4, 0, 65536},
    {&worktree_called_entry, 104, 1, 0, 1},
    {&worktree_called_entry, 105, 1, 0, UINT8_MAX},
    {&worktree_called_entry, 111, 1, 0, UINT8_MAX},
    {&worktree_answered_entry, 0, 8, 1, INT64_MAX},
    {&worktree_answered_entry, 8, 8, 1, INT64_MAX},
    {&worktree_answered_entry, 16, 8, 0, INT64_MAX},
    {&worktree_answered_entry, 24, 1, 0, UINT8_MAX},
    {&worktree_answered_entry, 55, 1, 0, UINT8_MAX},
    {&worktree_answered_entry, 56, 4, 0, UINT32_MAX},
    {&worktree_answered_entry, 60, 4, 0, UINT32_MAX},
    {&worktree_answered_entry, 64, 4, 0, UINT32_MAX},
    {&worktree_answered_entry, 68, 4, 0, UINT32_MAX},
    {&worktree_answered_entry, 72, 4, 0, UINT32_MAX},
    {&worktree_answered_entry, 76, 1, 1, 5},
    {&worktree_answered_entry, 77, 1, 0, 2},
    {&worktree_answered_entry, 78, 1, 0, 1},
    {&worktree_answered_entry, 79, 1, 0, 31},
    {&worktree_answered_entry, 80, 1, 0, 1},
    {&worktree_done_said_entry, 0, 8, 1, INT64_MAX},
    {&worktree_done_said_entry, 8, 8, 0, INT64_MAX},
    {&worktree_done_said_entry, 16, 8, 0, INT64_MAX},
    {&worktree_done_said_entry, 28, 1, 0, 32},
    {&worktree_offered_entry, 0, 8, 1, INT64_MAX},
    {&worktree_offered_entry, 8, 8, 0, INT64_MAX},
    {&worktree_offered_entry, 16, 8, 1, INT64_MAX},
    {&worktree_offered_entry, 24, 8, 0, INT64_MAX},
    {&worktree_offered_entry, 32, 1, 0, UINT8_MAX},
    {&worktree_offered_entry, 63, 1, 0, UINT8_MAX},
    {&worktree_offered_entry, 66, 1, 0, 32},
    {&worktree_offered_entry, 67, 1, 1, 7},
    {&worktree_offered_entry, 68, 4, 0, UINT32_MAX},
    {&worktree_line_seen_entry, 0, 8, 1, INT64_MAX},
    {&worktree_line_seen_entry, 8, 8, 0, INT64_MAX},
    {&worktree_line_seen_entry, 16, 4, 1, UINT32_MAX},
    {&worktree_line_seen_entry, 20, 1, 1, 255},
    {&worktree_line_seen_entry, 21, 1, 1, 255},
    {&worktree_line_seen_entry, 22, 1, 0, 255},
    {&worktree_closed_entry, 0, 8, 1, INT64_MAX},
    {&worktree_closed_entry, 8, 8, 0, INT64_MAX},
    {&worktree_closed_entry, 16, 8, 0, INT64_MAX},
    {&worktree_closed_entry, 24, 8, 0, INT64_MAX},
    {&worktree_closed_entry, 32, 4, 0, UINT32_MAX},
    {&worktree_closed_entry, 36, 1, 1, 4},
    {&worktree_quiet_entry, 0, 8, 1, INT64_MAX},
    {&worktree_quiet_entry, 8, 8, 1, INT64_MAX},
    {&worktree_quiet_entry, 16, 1, 1, 2},
    {&worktree_stopped_entry, 0, 8, 1, INT64_MAX},
    {&worktree_stopped_entry, 8, 8, 0, INT64_MAX},
    {&worktree_stopped_entry, 16, 1, 0, UINT8_MAX},
    {&worktree_stopped_entry, 47, 1, 0, UINT8_MAX},
    {&worktree_stopped_entry, 48, 2, 0, 4096},
    {&worktree_stopped_entry, 50, 1, 1, 4},
    {&worktree_stopped_entry, 51, 1, 1, 2},
};

static const spare_case spare_cases[] = {
    {&worktree_version_read_entry, 115, 5},
    {&worktree_opened_entry, 67, 1},
    {&worktree_scope_asked_entry, 57, 7},
    {&worktree_scope_changed_entry, 51, 5},
    {&worktree_edited_entry, 178, 1},
    {&worktree_edited_entry, 181, 3},
    {&worktree_row_said_entry, 74, 1},
    {&worktree_row_said_entry, 76, 4},
    {&worktree_moved_entry, 92, 4},
    {&worktree_edit_judged_entry, 75, 5},
    {&worktree_fitted_entry, 74, 6},
    {&worktree_called_entry, 102, 1},
    {&worktree_called_entry, 103, 1},
    {&worktree_answered_entry, 81, 3},
    {&worktree_answered_entry, 84, 4},
    {&worktree_done_said_entry, 29, 1},
    {&worktree_done_said_entry, 30, 2},
    {&worktree_line_seen_entry, 23, 1},
    {&worktree_line_seen_entry, 24, 8},
    {&worktree_closed_entry, 37, 3},
    {&worktree_quiet_entry, 17, 7},
    {&worktree_stopped_entry, 52, 4},
};

static const part_case part_cases[] = {
    {&worktree_opened_entry, 56, 0, 8192},
    {&worktree_opened_entry, 58, 0, 16384},
    {&worktree_scope_asked_entry, 52, 0, 8192},
    {&worktree_scope_changed_entry, 44, 0, 8192},
    {&worktree_edited_entry, 168, 1, 255},
    {&worktree_edited_entry, 170, 0, 61440},
    {&worktree_row_said_entry, 60, 1, 255},
    {&worktree_row_said_entry, 62, 0, 255},
    {&worktree_row_said_entry, 64, 0, 4096},
    {&worktree_row_said_entry, 66, 0, 4096},
    {&worktree_fitted_entry, 68, 0, 4096},
    {&worktree_called_entry, 100, 1, 8192},
    {&worktree_done_said_entry, 24, 0, 4096},
    {&worktree_done_said_entry, 26, 0, 8192},
    {&worktree_offered_entry, 64, 0, 512},
};

static const size_t least_count = sizeof least / sizeof least[0];
static const size_t field_count = sizeof field_cases / sizeof field_cases[0];
static const size_t spare_count = sizeof spare_cases / sizeof spare_cases[0];
static const size_t part_count = sizeof part_cases / sizeof part_cases[0];

static uint32_t build(const ev_entry *entry) {
    size_t index = 0;
    while (least[index].entry != entry) {
        index++;
    }
    memset(payload, 0, sizeof payload);
    memcpy(payload, least[index].fixed, entry->fixed_bytes);
    return least[index].bytes;
}

static void put(uint32_t place, uint32_t width, uint64_t value) {
    for (uint32_t byte = 0; byte < width; byte++) {
        payload[place + byte] = (unsigned char)(value >> 8u * byte & UINT8_MAX);
    }
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static evcat_validity with_value(const field_case *field, uint64_t value) {
    uint32_t length = build(field->entry);
    put(field->place, field->width, value);
    return verdict(field->entry, length);
}

static evcat_validity with_part(const part_case *part, uint32_t bytes) {
    uint32_t length = build(part->entry) - part->lowest + bytes;
    put(part->place, sizeof(uint16_t), bytes);
    return verdict(part->entry, length);
}

static void t_the_smallest_record_of_each_entry_is_valid(ctest_t *test) {
    CHECK_EQ_U64(test, least_count, worktree_library.entry_count);
    for (size_t index = 0; index < least_count; index++) {
        const ev_entry *entry = least[index].entry;
        CHECK_EQ_I64(test, verdict(entry, build(entry)), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(entry, entry->fixed_bytes - 1u), EVCAT_SHORT);
        CHECK_EQ_I64(test, verdict(entry, evcat_payload_max(entry) + 1u), EVCAT_LONG);
    }
}

static void t_every_field_takes_its_smallest_and_its_largest_value(ctest_t *test) {
    for (size_t index = 0; index < field_count; index++) {
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].highest), EVCAT_VALID);
    }
}

static void t_a_value_beyond_either_border_is_refused(ctest_t *test) {
    for (size_t index = 0; index < field_count; index++) {
        const field_case *field = &field_cases[index];
        uint64_t every_bit = UINT64_MAX >> (64u - 8u * field->width);
        if (field->lowest > 0) CHECK_EQ_I64(test, with_value(field, field->lowest - 1u), EVCAT_OUT_OF_RANGE);
        if (field->highest < every_bit) CHECK_EQ_I64(test, with_value(field, field->highest + 1u), EVCAT_OUT_OF_RANGE);
    }
}

static uint32_t build_largest(const ev_entry *entry) {
    uint32_t length = build(entry);
    for (size_t field = 0; field < field_count; field++) {
        const field_case *most = &field_cases[field];
        if (most->entry == entry) put(most->place, most->width, most->highest);
    }
    for (size_t part = 0; part < part_count; part++) {
        const part_case *text = &part_cases[part];
        if (text->entry != entry) continue;
        put(text->place, sizeof(uint16_t), text->highest);
        length += text->highest - text->lowest;
    }
    return length;
}

static void t_the_largest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < least_count; index++) {
        const ev_entry *entry = least[index].entry;
        uint32_t length = build_largest(entry);
        CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
        CHECK(test, verdict(entry, length + 1u) != EVCAT_VALID);
        if (entry->tail != EV_TAIL_NONE) CHECK_EQ_I64(test, verdict(entry, length - 1u), EVCAT_TAIL_MISMATCH);
    }
}

static void t_the_largest_edit_fits_an_event(ctest_t *test) {
    uint32_t length = build_largest(&worktree_edited_entry);
    CHECK_EQ_U64(test, length, 184 + 255 + 61440);
    CHECK_EQ_I64(test, verdict(&worktree_edited_entry, length), EVCAT_VALID);
    CHECK(test, evcat_payload_max(&worktree_edited_entry) <= EV_MAX_PAYLOAD_BYTES);
    CHECK_EQ_U64(test, evcat_payload_max(&worktree_edited_entry), length + WORKTREE_SEAL_ROOM);
}

static void t_a_find_in_the_longest_path_has_room(ctest_t *test) {
    const uint32_t path_and_line = WORKTREE_PATH_MOST + sizeof ":99999" - 1;
    uint32_t length = build(&worktree_offered_entry) + path_and_line;
    put(offsetof(worktree_offered, reason_bytes), sizeof(uint16_t), path_and_line);
    CHECK_EQ_U64(test, path_and_line, 261);
    CHECK_EQ_I64(test, verdict(&worktree_offered_entry, length), EVCAT_VALID);
}

static void t_an_unknown_bit_is_refused(ctest_t *test) {
    uint32_t length = build(&worktree_answered_entry);
    put(offsetof(worktree_answered, changed), 1, WORKTREE_LEFT_ALL);
    CHECK_EQ_I64(test, verdict(&worktree_answered_entry, length), EVCAT_VALID);
    put(offsetof(worktree_answered, changed), 1, WORKTREE_LEFT_ALL + 1);
    CHECK_EQ_I64(test, verdict(&worktree_answered_entry, length), EVCAT_OUT_OF_RANGE);
}

static void t_the_tables_name_every_field(ctest_t *test) {
    const size_t both_ends_of_a_list = 17;
    size_t fields = 0;
    for (size_t index = 0; index < worktree_library.entry_count; index++) {
        fields += worktree_library.entries[index]->field_count;
    }
    CHECK_EQ_U64(test, field_count - both_ends_of_a_list + spare_count + part_count, fields);
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    for (size_t index = 0; index < spare_count; index++) {
        const spare_case *spare = &spare_cases[index];
        for (uint32_t byte = 0; byte < spare->count; byte++) {
            uint32_t length = build(spare->entry);
            payload[spare->place + byte] = 1;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_OUT_OF_RANGE);
            payload[spare->place + byte] = 128;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_OUT_OF_RANGE);
        }
    }
}

static void t_each_text_has_its_smallest_and_largest_length(ctest_t *test) {
    for (size_t index = 0; index < part_count; index++) {
        const part_case *part = &part_cases[index];
        CHECK_EQ_I64(test, with_part(part, part->lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_part(part, part->highest), EVCAT_VALID);
        CHECK(test, with_part(part, part->highest + 1u) != EVCAT_VALID);
        if (part->lowest > 0) CHECK_EQ_I64(test, with_part(part, part->lowest - 1u), EVCAT_OUT_OF_RANGE);
    }
}

CTEST_SUITE("worktree_payload",
            {"the_smallest_record_of_each_entry_is_valid", t_the_smallest_record_of_each_entry_is_valid},
            {"every_field_takes_its_smallest_and_its_largest_value", t_every_field_takes_its_smallest_and_its_largest_value},
            {"a_value_beyond_either_border_is_refused", t_a_value_beyond_either_border_is_refused},
            {"the_largest_record_of_each_entry_is_valid", t_the_largest_record_of_each_entry_is_valid},
            {"the_largest_edit_fits_an_event", t_the_largest_edit_fits_an_event},
            {"a_find_in_the_longest_path_has_room", t_a_find_in_the_longest_path_has_room},
            {"an_unknown_bit_is_refused", t_an_unknown_bit_is_refused},
            {"the_tables_name_every_field", t_the_tables_name_every_field},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"each_text_has_its_smallest_and_largest_length", t_each_text_has_its_smallest_and_largest_length})

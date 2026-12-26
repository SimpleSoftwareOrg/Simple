#include "tools/landaudit/tests/landaudit_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void landaudit_kit_require(bool condition, const char *label) {
    if (condition) return;
    (void)fprintf(stderr, "landaudit test failed: %s\n", label);
    abort();
}

static void write_hex_bytes(char *out, size_t length, char fill, uint32_t number) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < length; index++) {
        out[index] = fill;
    }
    size_t cursor = length;
    uint32_t value = number;
    while (cursor > 0u && value > 0u) {
        cursor -= 1u;
        out[cursor] = digits[value & 0x0fu];
        value >>= 4u;
    }
    out[length] = '\0';
}

void landaudit_kit_fill_hex(char out[LANDAUDIT_HEX_ID + 1], char fill, uint32_t number) {
    write_hex_bytes(out, LANDAUDIT_HEX_ID, fill, number);
}

void landaudit_kit_fill_question(char out[LANDAUDIT_HEX_QUESTION + 1], uint32_t number) {
    write_hex_bytes(out, LANDAUDIT_HEX_QUESTION, '0', number);
}

void landaudit_kit_add_commit(landaudit_state *state, const landaudit_kit_commit_spec *spec) {
    landaudit_kit_require(state->commit_count < LANDAUDIT_COMMITS_MOST, "commit room");
    landaudit_commit *entry = &state->commits[state->commit_count];
    memset(entry, 0, sizeof *entry);
    landaudit_kit_fill_hex(entry->commit, 'a', spec->landing * 100u + spec->place);
    landaudit_kit_fill_hex(entry->tree, 'b', spec->tree_num);
    landaudit_kit_fill_question(entry->question, spec->question_num);
    entry->time_s = spec->time_s;
    entry->landing = spec->landing;
    entry->place = spec->place;
    entry->total = spec->total;
    entry->takes_back = spec->takes_back;
    entry->has_mark = true;
    state->commit_count += 1u;
}

void landaudit_kit_add_raw_commit(landaudit_state *state, uint64_t time_s, uint32_t commit_num, landmark_fault fault) {
    landaudit_kit_require(state->commit_count < LANDAUDIT_COMMITS_MOST, "raw commit room");
    landaudit_commit *entry = &state->commits[state->commit_count];
    memset(entry, 0, sizeof *entry);
    landaudit_kit_fill_hex(entry->commit, 'c', commit_num);
    landaudit_kit_fill_hex(entry->tree, 'd', commit_num);
    entry->time_s = time_s;
    entry->has_mark = false;
    entry->mark_fault = fault;
    state->commit_count += 1u;
}

void landaudit_kit_add_record(landaudit_state *state, const landaudit_kit_record_spec *spec) {
    landaudit_kit_add_long_record(state, spec, 1u);
}

bool landaudit_kit_compare(landaudit_state *state) {
    return landaudit_compare(state, 253402300799ULL);
}

void landaudit_kit_add_long_record(landaudit_state *state, const landaudit_kit_record_spec *spec, uint32_t total) {
    landaudit_kit_require(state->record_count < LANDAUDIT_RECORDS_MOST, "record room");
    landaudit_record *entry = &state->records[state->record_count];
    memset(entry, 0, sizeof *entry);
    landaudit_kit_fill_hex(entry->commit, 'a', spec->landing * 100u + total);
    landaudit_kit_fill_hex(entry->tree, 'b', spec->tree_num);
    landaudit_kit_fill_question(entry->question, spec->question_num);
    entry->landing = spec->landing;
    entry->has_offered = spec->offered_s > 0u;
    entry->offered_s = spec->offered_s;
    entry->landed_s = spec->landed_s;
    entry->has_good = spec->good_s > 0u;
    entry->good_s = spec->good_s;
    entry->takes_back = spec->takes_back;
    entry->undo_kind = spec->undo_kind;
    entry->has_read_after = spec->has_read_after;
    entry->read_after_s = spec->read_after_s;
    state->record_count += 1u;
}

void landaudit_kit_append_record_line(core_buf_t *buf, const landaudit_record *rec) {
    core_buf_put_u64(buf, rec->landing);
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(rec->commit));
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(rec->tree));
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(rec->question));
    core_buf_put_str(buf, core_str_from_cstr("\t-\t"));
    core_buf_put_u64(buf, rec->landed_s);
    core_buf_put_str(buf, core_str_from_cstr("\t-\t"));
    core_buf_put_u64(buf, rec->takes_back);
    core_buf_put_str(buf, core_str_from_cstr(rec->takes_back == 0u ? "\tnone\t-\n" : "\tplain\t-\n"));
}

bool landaudit_kit_writer(void *context, const char *text, size_t length) {
    landaudit_kit_capture *cap = context;
    if (cap->fail_on_write || length > LANDAUDIT_KIT_OUT_BYTES - cap->used) {
        return false;
    }
    memcpy(cap->bytes + cap->used, text, length);
    cap->used += length;
    return true;
}

uint32_t landaudit_kit_count_kind(const landaudit_state *state, landaudit_finding_kind kind) {
    uint32_t total = 0u;
    for (uint32_t index = 0u; index < state->finding_count; index++) {
        if (state->findings[index].kind == kind) {
            total += 1u;
        }
    }
    return total;
}

bool landaudit_kit_has_text(core_str_t text, const char *needle) {
    return core_str_find(text, core_str_from_cstr(needle)) != CORE_NPOS;
}

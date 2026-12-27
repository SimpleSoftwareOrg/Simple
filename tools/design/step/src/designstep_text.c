#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "tools/design/step/src/designstep_internal.h"

enum { LAST_CONTROL = 0x1Fu, DELETE_SIGN = 0x7Fu, LAST_LONG_CONTROL = 0x9Fu };

typedef struct designstep_cursor {
    char *target;
    size_t limit;
    size_t written;
} designstep_cursor;

static const char *const form_rule_names[DESIGNFORM_REASONS] = {
    [DESIGNFORM_OK] = "ok",
    [DESIGNFORM_BAD_ARGUMENT] = "bad_argument",
    [DESIGNFORM_BAD_SIZE] = "bad_size",
    [DESIGNFORM_BAD_BYTE] = "bad_byte",
    [DESIGNFORM_BAD_SPACE] = "bad_space",
    [DESIGNFORM_CUT] = "cut",
    [DESIGNFORM_BAD_VERSION] = "bad_version",
    [DESIGNFORM_BAD_KIND] = "bad_kind",
    [DESIGNFORM_UNKNOWN_WORD] = "unknown_word",
    [DESIGNFORM_BAD_SHAPE] = "bad_shape",
    [DESIGNFORM_BAD_NAME] = "bad_name",
    [DESIGNFORM_BAD_NUMBER] = "bad_number",
    [DESIGNFORM_BAD_VALUE] = "bad_value",
    [DESIGNFORM_BAD_FIELD] = "bad_field",
    [DESIGNFORM_BAD_HASH] = "bad_hash",
    [DESIGNFORM_BAD_PATH] = "bad_path",
    [DESIGNFORM_BAD_TEST] = "bad_test",
    [DESIGNFORM_NO_TEXT] = "no_text",
    [DESIGNFORM_TOO_MANY] = "too_many",
    [DESIGNFORM_TWICE] = "twice",
    [DESIGNFORM_OUT_OF_PLACE] = "out_of_place",
    [DESIGNFORM_NO_PARENT] = "no_parent",
    [DESIGNFORM_NO_RULE] = "no_rule",
    [DESIGNFORM_MISSING] = "missing",
};

static bool is_control(const unsigned char *here) {
    if (*here == UTF8_TWO_BYTE_LEAD_FIRST) return here[1] <= LAST_LONG_CONTROL;
    return *here <= LAST_CONTROL || *here == DELETE_SIGN;
}

static size_t sanitize_step(designstep_cursor *cursor, const unsigned char *here, size_t left) {
    size_t step = json_utf8_seq_len(here, left);
    if (step == 0u || is_control(here)) {
        if (cursor->written < cursor->limit) cursor->target[cursor->written++] = ' ';
        return step == 0u ? 1u : step;
    }
    if (cursor->written + step > cursor->limit) return left;
    memcpy(cursor->target + cursor->written, here, step);
    cursor->written += step;
    return step;
}

size_t designstep_sanitize(char *target, size_t cap, core_str_t source) {
    if (cap == 0u) return 0u;
    size_t limit = cap - 1u;
    if (limit > DESIGNSTEP_TEXT_BYTES) limit = DESIGNSTEP_TEXT_BYTES;
    designstep_cursor cursor = {.target = target, .limit = limit, .written = 0u};
    size_t offset = 0u;
    while (offset < source.len && cursor.written < cursor.limit) {
        const unsigned char *here = (const unsigned char *)source.ptr + offset;
        offset += sanitize_step(&cursor, here, source.len - offset);
    }
    target[cursor.written] = '\0';
    return cursor.written;
}

void designstep_set_error(designstep_error *error, designstep_where where, const char *rule, const char *text) {
    if (error == NULL || error->rule[0] != '\0') return;
    (void)designstep_sanitize(error->place, sizeof error->place, core_str_from_cstr(where.place));
    (void)snprintf(error->rule, sizeof error->rule, "%s", rule);
    (void)designstep_sanitize(error->text, sizeof error->text, core_str_from_cstr(text));
    error->line = where.line;
}

bool designstep_write_error(const designstep_error *error, core_buf_t *into) {
    if (error == NULL || into == NULL) return false;
    core_buf_put_str(into, core_str_from_cstr("designstep: "));
    core_buf_put_str(into, core_str_from_cstr(error->place));
    core_buf_put_char(into, ':');
    core_buf_put_u64(into, error->line);
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, core_str_from_cstr(error->rule));
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, core_str_from_cstr(error->text));
    core_buf_put_char(into, '\n');
    return !core_buf_overflow(into);
}

static size_t format_place(char *dest, size_t cap, designstep_where where) {
    int wrote = snprintf(dest, cap, "%s:%lu", where.place, (unsigned long)where.line);
    if (wrote <= 0) return 0u;
    size_t length = (size_t)wrote;
    return length < cap ? length : cap - 1u;
}

void designstep_add_find(designstep_state *state, designstep_where where, const char *rule, core_str_t text) {
    uint32_t index = state->report.finds;
    state->report.finds++;
    if (index >= CHECKREPORT_FIND_MAX) return;
    size_t place_len = format_place(state->find_places[index], sizeof state->find_places[index], where);
    size_t text_len = designstep_sanitize(state->find_texts[index], sizeof state->find_texts[index], text);
    core_str_t clean = {state->find_texts[index], text_len};
    if (core_str_trim(clean).len == 0u) {
        (void)snprintf(state->find_texts[index], sizeof state->find_texts[index], "empty or control line");
        clean = core_str_from_cstr(state->find_texts[index]);
    }
    state->report.find[index] = (checkreport_find){
        .place = {state->find_places[index], place_len},
        .rule = core_str_from_cstr(rule),
        .text = clean,
        .line = where.line,
    };
    state->report.find_count = index + 1u;
}

bool designstep_parse_number(core_str_t token, char prefix, uint32_t *number) {
    if (token.len < 2u || token.len > 5u) return false;
    if (token.ptr[0] != prefix || token.ptr[1] < '1' || token.ptr[1] > '9') return false;
    uint64_t parsed = 0u;
    core_str_t digits = {token.ptr + 1u, token.len - 1u};
    if (!core_parse_u64(digits, &parsed) || parsed == 0u || parsed > CHECKREPORT_NUMBER_MAX) return false;
    *number = (uint32_t)(parsed & UINT32_MAX);
    return true;
}

const char *designstep_form_rule(designform_reason reason) {
    return reason < DESIGNFORM_REASONS && form_rule_names[reason] != NULL ? form_rule_names[reason] : "bad_form";
}

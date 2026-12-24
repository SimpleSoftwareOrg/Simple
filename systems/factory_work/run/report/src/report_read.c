#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/report/report.h"
#include "systems/factory_work/run/report/src/report_done.h"

enum { FIELD_OTHER = 0, FIELD_CHECKS = 1, FIELD_QUESTIONS = 2, FIELD_DONE = 3 };

enum { ITEM_OTHER = 0, ITEM_COMMAND = 1, ITEM_RESULT = 2, ITEM_ANSWER = 3, ITEM_TEXT = 4, ITEM_NOTE = 5 };

enum { LEVEL_ROOT = 1, LEVEL_LIST = 2, LEVEL_CHECK = 3 };

static const char key_checks[] = "checks";
static const char key_questions[] = "open_questions";
static const char key_done[] = "done_when";
static const char key_answer[] = "answer";
static const char key_command[] = "command";
static const char key_result[] = "result";
static const char key_item[] = "item";
static const char key_note[] = "note";
static const char word_passed[] = "passed";
static const char word_failed[] = "failed";
static const char word_met[] = "met";
static const char word_not_met[] = "not met";

static bool same(core_str_t text, const char *word) {
    return text.len == strlen(word) && memcmp(text.ptr, word, text.len) == 0;
}

static bool begins(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool is_value(jpull_kind_t kind) {
    return begins(kind) || kind == JP_STRING || kind == JP_NUMBER || kind == JP_TRUE || kind == JP_FALSE || kind == JP_NULL;
}

static uint32_t field_of(core_str_t text) {
    if (same(text, key_checks)) return FIELD_CHECKS;
    if (same(text, key_done)) return FIELD_DONE;
    return same(text, key_questions) ? FIELD_QUESTIONS : FIELD_OTHER;
}

static uint32_t item_of(core_str_t text) {
    if (same(text, key_command)) return ITEM_COMMAND;
    if (same(text, key_answer)) return ITEM_ANSWER;
    if (same(text, key_item)) return ITEM_TEXT;
    if (same(text, key_note)) return ITEM_NOTE;
    return same(text, key_result) ? ITEM_RESULT : ITEM_OTHER;
}

static void take_key(report_reader *reader, core_str_t text) {
    if (reader->depth == LEVEL_ROOT) reader->field = field_of(text);
    if (reader->depth == LEVEL_CHECK) reader->item = item_of(text);
}

static void take_command(report_check *check, core_str_t text) {
    size_t len = text.len < REPORT_COMMAND ? text.len : REPORT_COMMAND;
    memset(check->command, 0, sizeof check->command);
    for (size_t index = 0; index < len; index++) check->command[index] = (char)report_plain((unsigned char)text.ptr[index]);
    check->len = len & UINT8_MAX;
}

static uint8_t result_of(core_str_t text) {
    if (same(text, word_passed)) return REPORT_PASSED;
    return same(text, word_failed) ? REPORT_FAILED : REPORT_OTHER;
}

static uint32_t answer_of(core_str_t text) {
    if (same(text, word_met)) return REPORT_MET;
    return same(text, word_not_met) ? REPORT_NOT_MET : REPORT_NOT_CHECKED;
}

static void take_answer(report_reader *reader, const jpull_tok_t *token) {
    if (reader->depth != LEVEL_CHECK || reader->field != FIELD_DONE || reader->item != ITEM_ANSWER) return;
    if (is_value(token->kind)) reader->answer = token->kind == JP_STRING ? answer_of(token->text) : REPORT_NOT_CHECKED;
}

static void take_words(report_reader *reader, const jpull_tok_t *token) {
    if (reader->depth != LEVEL_CHECK || reader->field != FIELD_DONE || token->kind != JP_STRING) return;
    if (reader->item == ITEM_TEXT) reader->item_bytes = report_words(reader->done_item, REPORT_ITEM, token->text);
    if (reader->item == ITEM_NOTE) reader->note_bytes = report_words(reader->done_note, REPORT_NOTE, token->text);
}

static void take_member(report_reader *reader, const jpull_tok_t *token) {
    if (reader->depth != LEVEL_CHECK || reader->field != FIELD_CHECKS || token->kind != JP_STRING) return;
    if (reader->item == ITEM_COMMAND) take_command(&reader->current, token->text);
    if (reader->item == ITEM_RESULT) reader->current.result = result_of(token->text);
}

static void keep_check(report_reader *reader, report *into) {
    if (into->checks < REPORT_CHECKS) into->rows[into->checks] = reader->current;
    into->checks++;
    into->passed += reader->current.result == REPORT_PASSED ? 1u : 0u;
    into->failed += reader->current.result == REPORT_FAILED ? 1u : 0u;
}

static void keep_answer(report_reader *reader, uint32_t answer, report *into) {
    report_done_keep(reader, answer, into);
    into->met += answer == REPORT_MET ? 1u : 0u;
    into->not_met += answer == REPORT_NOT_MET ? 1u : 0u;
    into->not_checked += answer == REPORT_NOT_CHECKED ? 1u : 0u;
}

static void open_level(report_reader *reader, jpull_kind_t kind) {
    if (reader->depth == LEVEL_LIST && reader->field == FIELD_CHECKS && kind == JP_BEGIN_OBJ) {
        memset(&reader->current, 0, sizeof reader->current);
        reader->current.result = REPORT_OTHER;
    }
    if (reader->depth == LEVEL_LIST) {
        reader->answer = REPORT_NOT_CHECKED;
        reader->item = ITEM_OTHER;
        reader->item_bytes = 0;
        reader->note_bytes = 0;
    }
    if (reader->depth == LEVEL_ROOT && reader->field == FIELD_DONE && kind != JP_BEGIN_ARR) reader->field = FIELD_OTHER;
    reader->depth++;
}

static void close_level(report_reader *reader, jpull_kind_t kind, report *into) {
    if (reader->depth == LEVEL_CHECK && reader->field == FIELD_CHECKS && kind == JP_END_OBJ) keep_check(reader, into);
    reader->depth--;
    if (reader->depth == LEVEL_LIST && reader->field == FIELD_DONE) keep_answer(reader, reader->answer, into);
}

static void count_bare_answer(report_reader *reader, jpull_kind_t kind, report *into) {
    if (reader->depth != LEVEL_LIST || reader->field != FIELD_DONE) return;
    if (!is_value(kind) || begins(kind)) return;
    reader->item_bytes = 0;
    reader->note_bytes = 0;
    keep_answer(reader, REPORT_NOT_CHECKED, into);
}

static bool wrong_shape(const report_reader *reader, jpull_kind_t kind) {
    if (reader->depth == 0u) return kind != JP_BEGIN_OBJ;
    return reader->depth == LEVEL_ROOT && reader->field == FIELD_CHECKS && is_value(kind) && kind != JP_BEGIN_ARR;
}

static void count_question(const report_reader *reader, jpull_kind_t kind, report *into) {
    if (reader->depth == LEVEL_LIST && reader->field == FIELD_QUESTIONS && is_value(kind)) into->questions++;
}

static bool take_token(report_reader *reader, const jpull_tok_t *token, report *into) {
    jpull_kind_t kind = token->kind;
    if (kind == JP_ERROR || kind == JP_NEED_MORE || wrong_shape(reader, kind)) return false;
    count_question(reader, kind, into);
    count_bare_answer(reader, kind, into);
    if (kind == JP_KEY) take_key(reader, token->text);
    take_member(reader, token);
    take_words(reader, token);
    take_answer(reader, token);
    if (begins(kind)) open_level(reader, kind);
    if (kind == JP_END_OBJ || kind == JP_END_ARR) close_level(reader, kind, into);
    return true;
}

static bool walk(report_reader *reader, size_t len, report *into) {
    jpull_tok_t token;
    for (size_t count = 0; count <= len + 1u; count++) {
        if (jpull_next(&reader->parser, &token) == JP_END) return true;
        if (!take_token(reader, &token, into)) return false;
    }
    return false;
}

bool report_read(report_reader *reader, const unsigned char *bytes, size_t len, report *into) {
    jpull_limits_t limits = {.max_depth = REPORT_DEPTH, .max_string = SIZE_MAX};
    bool read;
    if (into != NULL) memset(into, 0, sizeof *into);
    if (reader == NULL || into == NULL || bytes == NULL || len > REPORT_BYTES_MAX) return false;
    memset(reader, 0, sizeof *reader);
    if (!jpull_init(&reader->parser, reader->scratch, sizeof reader->scratch, &limits)) return false;
    if (!jpull_feed(&reader->parser, (core_str_t){(const char *)bytes, len}, true)) return false;
    read = walk(reader, len, into);
    if (!read) memset(into, 0, sizeof *into);
    return read;
}

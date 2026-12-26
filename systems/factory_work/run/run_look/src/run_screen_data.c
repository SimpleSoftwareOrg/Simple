#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { RUN_SCREEN_DIGITS = 24, RUN_SCREEN_JSON_MAX = A2UI_MAX_OUTBOUND_LINE - RUN_SCREEN_WORDS_MAX };

typedef a2ui_view_rc_t (*run_screen_part)(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words);

static json_writer_t *json_open(const uiscreens_draw *draw, core_buf_t *json) {
    json_writer_t *writer = &draw->scratch->wire.writer;
    (void)core_buf_init(json, (char *)draw->scratch->wire.room, RUN_SCREEN_JSON_MAX);
    (void)json_w_init(writer, json);
    return writer;
}

static a2ui_view_rc_t json_close(const uiscreens_draw *draw, const char *path, const core_buf_t *json) {
    if (!json_w_done(&draw->scratch->wire.writer)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_set_data_json(draw->out, draw->scratch, core_str_from_cstr(path), core_buf_str(json));
}

static a2ui_view_rc_t put_words(const uiscreens_draw *draw, const char *path, const core_buf_t *words) {
    core_buf_t json;
    json_w_string(json_open(draw, &json), core_buf_str(words));
    return json_close(draw, path, &json);
}

static a2ui_view_rc_t put_flag(const uiscreens_draw *draw, const char *path, bool lit) {
    core_buf_t json;
    json_w_bool(json_open(draw, &json), lit);
    return json_close(draw, path, &json);
}

static a2ui_view_rc_t put_empty(const uiscreens_draw *draw, const char *path) {
    core_buf_t json;
    json_w_string(json_open(draw, &json), (core_str_t){NULL, 0});
    return json_close(draw, path, &json);
}

static a2ui_view_rc_t put_fixed(const uiscreens_draw *draw, const char *path, const char *json) {
    return a2ui_view_set_data_json(draw->out, draw->scratch, core_str_from_cstr(path), core_str_from_cstr(json));
}

static a2ui_view_rc_t data_facts(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    a2ui_view_rc_t step_rc;
    core_buf_truncate(words, 0);
    run_screen_say_facts(words, sight);
    step_rc = put_words(draw, "/facts", words);
    core_buf_truncate(words, 0);
    run_screen_say_spent(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/spent", words);
    return step_rc;
}

static a2ui_view_rc_t data_status(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    a2ui_view_rc_t step_rc;
    core_buf_truncate(words, 0);
    run_screen_say_run(words, sight);
    step_rc = put_words(draw, "/run", words);
    core_buf_truncate(words, 0);
    run_screen_say_phase(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/phase", words);
    core_buf_truncate(words, 0);
    run_screen_say_time(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/time", words);
    return step_rc == A2UI_VIEW_OK ? data_facts(draw, sight, words) : step_rc;
}

static a2ui_view_rc_t data_run(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    a2ui_view_rc_t step_rc;
    core_buf_truncate(words, 0);
    run_screen_say_why(words, sight);
    step_rc = put_words(draw, "/why", words);
    core_buf_truncate(words, 0);
    run_screen_say_answer(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/answer", words);
    core_buf_truncate(words, 0);
    run_screen_say_listing(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/listing", words);
    return step_rc;
}

static a2ui_view_rc_t data_result(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    a2ui_view_rc_t step_rc;
    core_buf_truncate(words, 0);
    run_screen_say_result(words, sight);
    step_rc = put_words(draw, "/result", words);
    core_buf_truncate(words, 0);
    run_screen_say_pull(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/pull", words);
    return step_rc;
}

static bool is_asking(const run_screen_sight *sight) {
    return sight != NULL && sight->issues != NULL && sight->issues->asking != 0u;
}

static a2ui_view_rc_t data_flags(const uiscreens_draw *draw, const run_screen_sight *sight) {
    a2ui_view_rc_t step_rc = put_flag(draw, "/active", run_screen_full(sight));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/stopping", run_screen_stopping(sight));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/asking", is_asking(sight));
    return step_rc;
}

bool run_screen_can(const run_screen_sight *sight, uint8_t verb) {
    if (verb == RUN_VERB_STOP && run_screen_stopping(sight)) return false;
    if (verb == RUN_VERB_RETRY && run_screen_full(sight)) return false;
    return run_ledger_can(run_screen_row(sight), verb);
}

static a2ui_view_rc_t data_can(const uiscreens_draw *draw, const run_screen_sight *sight) {
    a2ui_view_rc_t step_rc = put_flag(draw, "/can/stop", run_screen_can(sight, RUN_VERB_STOP));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/publish", run_screen_can(sight, RUN_VERB_PUBLISH));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/discard", run_screen_can(sight, RUN_VERB_DISCARD));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/retry", run_screen_can(sight, RUN_VERB_RETRY));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/patch", run_ledger_has_patch(run_screen_row(sight)));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/said", run_ledger_has_words(run_screen_row(sight)));
    return step_rc;
}

void run_screen_put_member(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

void run_screen_put_last(json_writer_t *writer, core_buf_t *words) {
    json_w_begin_object(writer);
    run_screen_put_member(writer, "id", core_str_from_cstr("more"));
    run_screen_put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
}

static void put_issue(json_writer_t *writer, const listing_row *row, core_buf_t *words) {
    char digits[RUN_SCREEN_DIGITS];
    core_buf_t number;
    (void)core_buf_init(&number, digits, sizeof digits);
    core_buf_put_u64(&number, row->number);
    json_w_begin_object(writer);
    run_screen_put_member(writer, "id", core_buf_str(&number));
    core_buf_truncate(words, 0);
    run_screen_say_title(words, row->title);
    run_screen_put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
}

static a2ui_view_rc_t data_issues(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    const run_issues_book *book = sight == NULL || run_screen_full(sight) ? NULL : sight->issues;
    core_str_t text = run_issues_text(book);
    core_buf_t json;
    json_writer_t *writer = json_open(draw, &json);
    listing_row row;
    size_t from = 0;
    json_w_begin_array(writer);
    for (uint32_t shown = 0; shown < run_screen_issues_shown(sight) && from < text.len; shown++) {
        from = listing_next(text, from, &row);
        if (from == 0u) break;
        put_issue(writer, &row, words);
    }
    json_w_end_array(writer);
    return json_close(draw, "/issues", &json);
}

static void put_file(json_writer_t *writer, uint32_t place, core_str_t row, core_buf_t *words) {
    core_buf_truncate(words, 0);
    core_buf_put_u64(words, place);
    json_w_begin_object(writer);
    run_screen_put_member(writer, "id", core_buf_str(words));
    core_buf_truncate(words, 0);
    run_screen_say_file(words, row);
    run_screen_put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
}

static void put_more(json_writer_t *writer, uint32_t left, core_buf_t *words) {
    core_buf_truncate(words, 0);
    run_words_put(words, "(");
    core_buf_put_u64(words, left);
    run_words_put(words, " more)");
    run_screen_put_last(writer, words);
}

static core_str_t rows_of(const run_screen_sight *sight, const run_ledger_row *row) {
    const run_view *screen = sight == NULL ? NULL : sight->screen;
    if (screen == NULL || row == NULL || screen->run_id != row->run_id) return (core_str_t){NULL, 0};
    if (screen->rows_bytes > RUN_SCREEN_ROWS_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){screen->rows, screen->rows_bytes};
}

static a2ui_view_rc_t data_files(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    const run_ledger_row *row = run_screen_row(sight);
    core_str_t rest = rows_of(sight, row);
    core_buf_t json;
    json_writer_t *writer = json_open(draw, &json);
    uint32_t shown = 0;
    json_w_begin_array(writer);
    while (shown < RUN_SCREEN_FILES_MAX && rest.len > 0u) {
        core_str_t line;
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        shown++;
        put_file(writer, shown, line, words);
    }
    if (row != NULL && row->files > shown) put_more(writer, row->files - shown, words);
    json_w_end_array(writer);
    return json_close(draw, "/files", &json);
}

static a2ui_view_rc_t data_earlier(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    core_buf_t json;
    run_screen_put_earlier(json_open(draw, &json), sight, words);
    return json_close(draw, "/earlier", &json);
}

static a2ui_view_rc_t data_other(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    core_buf_t json;
    a2ui_view_rc_t step_rc;
    run_screen_put_other(json_open(draw, &json), sight, words);
    step_rc = json_close(draw, "/other", &json);
    core_buf_truncate(words, 0);
    run_screen_say_stop_label(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/stop", words);
    return step_rc;
}

static a2ui_view_rc_t data_card(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    const run_ledger_row *row = run_screen_row(sight);
    core_buf_t json;
    json_writer_t *writer = json_open(draw, &json);
    json_w_begin_array(writer);
    if (row != NULL) {
        core_buf_truncate(words, 0);
        core_buf_put_u64(words, row->run_id);
        json_w_begin_object(writer);
        run_screen_put_member(writer, "id", core_buf_str(words));
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
    return json_close(draw, "/card", &json);
}

static a2ui_view_rc_t data_patch(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    core_buf_t json;
    run_screen_put_patch(json_open(draw, &json), sight, words);
    return json_close(draw, "/patch", &json);
}

static a2ui_view_rc_t data_disk(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    core_buf_t json;
    a2ui_view_rc_t step_rc;
    core_buf_truncate(words, 0);
    (void)run_screen_say_free(words, sight);
    step_rc = put_words(draw, "/free", words);
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    run_screen_put_disk(json_open(draw, &json), sight, words);
    return json_close(draw, "/disk", &json);
}

static a2ui_view_rc_t data_form(const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc = put_empty(draw, "/issue");
    if (step_rc == A2UI_VIEW_OK) step_rc = put_empty(draw, "/minutes");
    if (step_rc == A2UI_VIEW_OK) step_rc = put_empty(draw, "/steps");
    if (step_rc == A2UI_VIEW_OK) step_rc = put_fixed(draw, "/again", "{}");
    if (step_rc == A2UI_VIEW_OK) step_rc = put_fixed(draw, "/nav", "{\"route\":\"read\",\"stack\":[]}");
    return step_rc;
}

a2ui_view_rc_t run_screen_data(const uiscreens_draw *draw, const run_screen_sight *sight) {
    static const run_screen_part parts[] = {data_status, data_run, data_issues, data_result, data_files,
                                            data_earlier, data_other, data_card, data_patch, data_disk};
    core_buf_t words;
    a2ui_view_rc_t step_rc = data_form(draw);
    (void)core_buf_init(&words, (char *)draw->scratch->wire.room + RUN_SCREEN_JSON_MAX, RUN_SCREEN_WORDS_MAX);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_flags(draw, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_can(draw, sight);
    for (size_t index = 0; step_rc == A2UI_VIEW_OK && index < sizeof parts / sizeof parts[0]; index++) step_rc = parts[index](draw, sight, &words);
    return step_rc;
}

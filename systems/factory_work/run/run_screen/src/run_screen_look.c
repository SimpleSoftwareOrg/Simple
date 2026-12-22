#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"
#include "systems/factory_work/run/run_screen/src/run_screen_page.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

typedef struct run_screen_prop {
    const char *key;
    const char *json;
} run_screen_prop;

typedef struct run_screen_part {
    const char *name;
    const char *type;
    const run_screen_prop *props;
    uint32_t count;
    run_screen_live live;
} run_screen_part;

static const char RUN_SCREEN_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

enum { RUN_SCREEN_DIGITS = 24, RUN_SCREEN_JSON_MAX = A2UI_MAX_OUTBOUND_LINE - RUN_SCREEN_WORDS_MAX };

static const run_screen_prop root_props[] = {
    {"child", "\"run_page\""},
};
static const run_screen_prop run_title_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.table.v1\""},
    {"title", "\"Run an agent on an issue\""},
    {"children", "[]"},
};
static const run_screen_prop run_form_props[] = {
    {"align", "\"end\""},
    {"children", "[\"run_issue\",\"run_start\",\"run_reload\"]"},
};
static const run_screen_prop run_issue_props[] = {
    {"label", "\"Issue number\""},
    {"value", "{\"@path\":\"/issue\"}"},
    {"weight", "1"},
};
static const run_screen_prop run_start_props[] = {
    {"child", "\"run_start_label\""},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"issue\":{\"@path\":\"/issue\"}}}}"},
    {"@checks", "[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},\"message\":\"Another run is going\"}]"},
};
static const run_screen_prop run_start_label_props[] = {
    {"text", "\"Start\""},
};
static const run_screen_prop run_reload_props[] = {
    {"child", "\"run_reload_label\""},
    {"action", "{\"event\":{\"name\":\"issues\"}}"},
    {"juiBusy", "{\"@path\":\"/asking\"}"},
};
static const run_screen_prop run_reload_label_props[] = {
    {"text", "\"Reload issues\""},
};
static const run_screen_prop run_listing_props[] = {
    {"text", "{\"@path\":\"/listing\"}"},
    {"variant", "\"caption\""},
};
static const run_screen_prop run_issues_props[] = {
    {"children", "{\"path\":\"/issues\",\"componentId\":\"issue_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop issue_row_props[] = {
    {"align", "\"center\""},
    {"children", "[\"issue_text\",\"issue_start\",\"issue_end\"]"},
};
static const run_screen_prop issue_text_props[] = {
    {"text", "{\"@call\":\"formatString\",\"args\":{\"value\":\"#${n} ${t}\"}}"},
    {"weight", "1"},
};
static const run_screen_prop issue_start_props[] = {
    {"child", "\"issue_start_label\""},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"issue\":{\"@path\":\"n\"}}}}"},
};
static const run_screen_prop issue_start_label_props[] = {
    {"text", "\"Start\""},
};
static const run_screen_prop issue_end_props[] = {
    {"text", "\" \""},
};
static const run_screen_prop run_card_props[] = {
    {"child", "\"run_run\""},
    {"weight", "2"},
};
static const run_screen_prop run_status_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"children", "[\"run_phase\"]"},
};
static const run_screen_prop run_phase_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"title", "{\"@path\":\"/phase\"}"},
    {"time", "{\"@path\":\"/time\"}"},
    {"child", "\"run_facts\""},
};
static const run_screen_prop run_facts_props[] = {
    {"text", "{\"@path\":\"/facts\"}"},
};
static const run_screen_prop run_result_props[] = {
    {"text", "{\"@path\":\"/result\"}"},
};
static const run_screen_prop run_pull_props[] = {
    {"text", "{\"@path\":\"/pull\"}"},
};
static const run_screen_prop run_why_props[] = {
    {"text", "{\"@path\":\"/why\"}"},
};
static const run_screen_prop run_answer_props[] = {
    {"text", "{\"@path\":\"/answer\"}"},
};
static const run_screen_prop run_buttons_props[] = {
    {"children", "[\"run_stop\",\"run_publish\",\"run_discard\",\"run_retry\"]"},
};
static const run_screen_prop run_stop_props[] = {
    {"child", "\"run_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"juiBusy", "{\"@path\":\"/stopping\"}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/stop\"},\"message\":\"No run can be stopped now\"}]"},
};
static const run_screen_prop run_stop_label_props[] = {
    {"text", "\"Stop\""},
};
static const run_screen_prop run_publish_props[] = {
    {"child", "\"run_publish_label\""},
    {"action", "{\"event\":{\"name\":\"publish\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"variant", "\"primary\""},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/publish\"},\"message\":\"Only a ready run with a good patch can be published\"}]"},
};
static const run_screen_prop run_publish_label_props[] = {
    {"text", "\"Publish\""},
};
static const run_screen_prop run_discard_props[] = {
    {"child", "\"run_discard_label\""},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/discard\"},\"message\":\"Only a run that has ended can be discarded\"}]"},
};
static const run_screen_prop run_discard_label_props[] = {
    {"text", "\"Discard\""},
};
static const run_screen_prop run_retry_props[] = {
    {"child", "\"run_retry_label\""},
    {"action", "{\"event\":{\"name\":\"retry\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/retry\"},\"message\":\"Only a run that has ended can be tried again\"}]"},
};
static const run_screen_prop run_retry_label_props[] = {
    {"text", "\"Retry\""},
};
static const run_screen_prop run_body_props[] = {
    {"weight", "1"},
};
static const run_screen_prop run_log_area_props[] = {
    {"children", "[\"run_log_frame\"]"},
    {"weight", "3"},
};
static const run_screen_prop run_log_frame_props[] = {
    {"children", "[\"run_log_inner\"]"},
    {"weight", "1"},
};
static const run_screen_prop run_log_inner_props[] = {
    {"children", "[\"run_log\"]"},
    {"weight", "1"},
};
static const run_screen_prop run_log_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.log.v1\""},
    {"label", "\"Output\""},
    {"maxLines", "40"},
    {"weight", "1"},
};
static const run_screen_prop run_side_props[] = {
    {"children", "[\"run_files\"]"},
    {"weight", "2"},
};
static const run_screen_prop run_files_props[] = {
    {"children", "{\"path\":\"/files\",\"componentId\":\"file_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop file_row_props[] = {
    {"text", "{\"@path\":\"t\"}"},
    {"variant", "\"caption\""},
};

static const run_screen_part run_screen_parts[] = {
    {"root", "Card", root_props, sizeof root_props / sizeof root_props[0], RUN_SCREEN_FIXED},
    {"run_page", "Column", NULL, 0, RUN_SCREEN_LIVE_PAGE},
    {"run_title", "Descriptions", run_title_props, sizeof run_title_props / sizeof run_title_props[0], RUN_SCREEN_FIXED},
    {"run_form", "Row", run_form_props, sizeof run_form_props / sizeof run_form_props[0], RUN_SCREEN_FIXED},
    {"run_issue", "TextField", run_issue_props, sizeof run_issue_props / sizeof run_issue_props[0], RUN_SCREEN_FIXED},
    {"run_start", "Button", run_start_props, sizeof run_start_props / sizeof run_start_props[0], RUN_SCREEN_LIVE_START},
    {"run_start_label", "Text", run_start_label_props, sizeof run_start_label_props / sizeof run_start_label_props[0], RUN_SCREEN_FIXED},
    {"run_reload", "Button", run_reload_props, sizeof run_reload_props / sizeof run_reload_props[0], RUN_SCREEN_FIXED},
    {"run_reload_label", "Text", run_reload_label_props, sizeof run_reload_label_props / sizeof run_reload_label_props[0], RUN_SCREEN_FIXED},
    {"run_listing", "Text", run_listing_props, sizeof run_listing_props / sizeof run_listing_props[0], RUN_SCREEN_FIXED},
    {"run_issues", "List", run_issues_props, sizeof run_issues_props / sizeof run_issues_props[0], RUN_SCREEN_FIXED},
    {"issue_row", "Row", issue_row_props, sizeof issue_row_props / sizeof issue_row_props[0], RUN_SCREEN_FIXED},
    {"issue_text", "Text", issue_text_props, sizeof issue_text_props / sizeof issue_text_props[0], RUN_SCREEN_FIXED},
    {"issue_start", "Button", issue_start_props, sizeof issue_start_props / sizeof issue_start_props[0], RUN_SCREEN_FIXED},
    {"issue_start_label", "Text", issue_start_label_props, sizeof issue_start_label_props / sizeof issue_start_label_props[0], RUN_SCREEN_FIXED},
    {"issue_end", "Text", issue_end_props, sizeof issue_end_props / sizeof issue_end_props[0], RUN_SCREEN_FIXED},
    {"run_card", "Card", run_card_props, sizeof run_card_props / sizeof run_card_props[0], RUN_SCREEN_FIXED},
    {"run_run", "Column", NULL, 0, RUN_SCREEN_LIVE_RUN},
    {"run_status", "Timeline", run_status_props, sizeof run_status_props / sizeof run_status_props[0], RUN_SCREEN_FIXED},
    {"run_phase", "TimelineItem", run_phase_props, sizeof run_phase_props / sizeof run_phase_props[0], RUN_SCREEN_LIVE_TONE},
    {"run_facts", "Text", run_facts_props, sizeof run_facts_props / sizeof run_facts_props[0], RUN_SCREEN_FIXED},
    {"run_result", "Text", run_result_props, sizeof run_result_props / sizeof run_result_props[0], RUN_SCREEN_FIXED},
    {"run_pull", "Text", run_pull_props, sizeof run_pull_props / sizeof run_pull_props[0], RUN_SCREEN_FIXED},
    {"run_why", "Text", run_why_props, sizeof run_why_props / sizeof run_why_props[0], RUN_SCREEN_FIXED},
    {"run_answer", "Text", run_answer_props, sizeof run_answer_props / sizeof run_answer_props[0], RUN_SCREEN_FIXED},
    {"run_buttons", "Row", run_buttons_props, sizeof run_buttons_props / sizeof run_buttons_props[0], RUN_SCREEN_FIXED},
    {"run_stop", "Button", run_stop_props, sizeof run_stop_props / sizeof run_stop_props[0], RUN_SCREEN_FIXED},
    {"run_stop_label", "Text", run_stop_label_props, sizeof run_stop_label_props / sizeof run_stop_label_props[0], RUN_SCREEN_FIXED},
    {"run_publish", "Button", run_publish_props, sizeof run_publish_props / sizeof run_publish_props[0], RUN_SCREEN_FIXED},
    {"run_publish_label", "Text", run_publish_label_props, sizeof run_publish_label_props / sizeof run_publish_label_props[0], RUN_SCREEN_FIXED},
    {"run_discard", "Button", run_discard_props, sizeof run_discard_props / sizeof run_discard_props[0], RUN_SCREEN_FIXED},
    {"run_discard_label", "Text", run_discard_label_props, sizeof run_discard_label_props / sizeof run_discard_label_props[0], RUN_SCREEN_FIXED},
    {"run_retry", "Button", run_retry_props, sizeof run_retry_props / sizeof run_retry_props[0], RUN_SCREEN_FIXED},
    {"run_retry_label", "Text", run_retry_label_props, sizeof run_retry_label_props / sizeof run_retry_label_props[0], RUN_SCREEN_FIXED},
    {"run_body", "Row", run_body_props, sizeof run_body_props / sizeof run_body_props[0], RUN_SCREEN_LIVE_BODY},
    {"run_log_area", "Column", run_log_area_props, sizeof run_log_area_props / sizeof run_log_area_props[0], RUN_SCREEN_FIXED},
    {"run_log_frame", "Column", run_log_frame_props, sizeof run_log_frame_props / sizeof run_log_frame_props[0], RUN_SCREEN_FIXED},
    {"run_log_inner", "Column", run_log_inner_props, sizeof run_log_inner_props / sizeof run_log_inner_props[0], RUN_SCREEN_FIXED},
    {"run_log", "LogView", run_log_props, sizeof run_log_props / sizeof run_log_props[0], RUN_SCREEN_FIXED},
    {"run_side", "Column", run_side_props, sizeof run_side_props / sizeof run_side_props[0], RUN_SCREEN_FIXED},
    {"run_files", "List", run_files_props, sizeof run_files_props / sizeof run_files_props[0], RUN_SCREEN_FIXED},
    {"file_row", "Text", file_row_props, sizeof file_row_props / sizeof file_row_props[0], RUN_SCREEN_FIXED},
};

static core_str_t run_screen_text(const char *text) {
    return core_str_from_cstr(text);
}

static a2ui_view_rc_t run_screen_put_part(const uiscreens_draw *draw, const run_screen_part *part) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, run_screen_text(part->name), run_screen_text(part->type));
    for (uint32_t index = 0; index < part->count && step_rc == A2UI_VIEW_OK; index++) {
        const run_screen_prop *prop = &part->props[index];
        step_rc = a2ui_view_prop_json(draw->out, draw->scratch, run_screen_text(prop->key), run_screen_text(prop->json));
    }
    if (step_rc != A2UI_VIEW_OK || part->live == RUN_SCREEN_FIXED) return step_rc;
    return run_screen_put_live(draw, draw->state, part->live);
}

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
    core_buf_truncate(words, 0);
    run_screen_say_facts(words, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = put_words(draw, "/facts", words);
    return step_rc;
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
    a2ui_view_rc_t step_rc = put_flag(draw, "/active", run_screen_active(sight));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/stopping", run_screen_stopping(sight));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/asking", is_asking(sight));
    return step_rc;
}

static bool can(const run_screen_sight *sight, uint8_t verb) {
    if (verb == RUN_VERB_STOP && run_screen_stopping(sight)) return false;
    if (verb == RUN_VERB_RETRY && run_screen_active(sight)) return false;
    return run_ledger_can(run_screen_row(sight), verb);
}

static a2ui_view_rc_t data_can(const uiscreens_draw *draw, const run_screen_sight *sight) {
    a2ui_view_rc_t step_rc = put_flag(draw, "/can/stop", can(sight, RUN_VERB_STOP));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/publish", can(sight, RUN_VERB_PUBLISH));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/discard", can(sight, RUN_VERB_DISCARD));
    if (step_rc == A2UI_VIEW_OK) step_rc = put_flag(draw, "/can/retry", can(sight, RUN_VERB_RETRY));
    return step_rc;
}

static void put_member(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

static void put_issue(json_writer_t *writer, const listing_row *row, uint32_t rows, core_buf_t *words) {
    char digits[RUN_SCREEN_DIGITS];
    core_buf_t number;
    (void)core_buf_init(&number, digits, sizeof digits);
    core_buf_put_u64(&number, row->number);
    json_w_begin_object(writer);
    put_member(writer, "n", core_buf_str(&number));
    core_buf_truncate(words, 0);
    run_screen_say_title(words, row->title, rows);
    put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
}

static a2ui_view_rc_t data_issues(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *words) {
    const run_issues_book *book = sight == NULL || run_screen_active(sight) ? NULL : sight->issues;
    core_str_t text = run_issues_text(book);
    core_buf_t json;
    json_writer_t *writer = json_open(draw, &json);
    listing_row row;
    size_t from = 0;
    json_w_begin_array(writer);
    for (uint32_t shown = 0; shown < RUN_SCREEN_ISSUES_MAX && from < text.len; shown++) {
        from = listing_next(text, from, &row);
        if (from == 0u) break;
        put_issue(writer, &row, book->count, words);
    }
    json_w_end_array(writer);
    return json_close(draw, "/issues", &json);
}

static void put_file(json_writer_t *writer, core_str_t row, core_buf_t *words) {
    core_buf_truncate(words, 0);
    run_screen_say_file(words, row);
    json_w_begin_object(writer);
    put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
}

static void put_more(json_writer_t *writer, uint32_t left, core_buf_t *words) {
    core_buf_truncate(words, 0);
    run_screen_put_word(words, "(");
    core_buf_put_u64(words, left);
    run_screen_put_word(words, " more)");
    json_w_begin_object(writer);
    put_member(writer, "t", core_buf_str(words));
    json_w_end_object(writer);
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
        put_file(writer, line, words);
        shown++;
    }
    if (row != NULL && row->files > shown) put_more(writer, row->files - shown, words);
    json_w_end_array(writer);
    return json_close(draw, "/files", &json);
}

static a2ui_view_rc_t run_screen_data(const uiscreens_draw *draw, const run_screen_sight *sight) {
    core_buf_t words;
    a2ui_view_rc_t step_rc = put_empty(draw, "/issue");
    (void)core_buf_init(&words, (char *)draw->scratch->wire.room + RUN_SCREEN_JSON_MAX, RUN_SCREEN_WORDS_MAX);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_flags(draw, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_can(draw, sight);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_status(draw, sight, &words);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_run(draw, sight, &words);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_issues(draw, sight, &words);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_result(draw, sight, &words);
    if (step_rc == A2UI_VIEW_OK) step_rc = data_files(draw, sight, &words);
    return step_rc;
}

a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (draw == NULL || draw->out == NULL || draw->scratch == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return A2UI_VIEW_OK;
    if (draw->state != NULL && draw->bytes != sizeof(run_screen_sight)) return A2UI_VIEW_BAD_ARG;
    step_rc = a2ui_view_set_meta(draw->out, run_screen_text("1.0"), run_screen_text("run"), run_screen_text(RUN_SCREEN_CATALOG));
    for (size_t index = 0; index < sizeof run_screen_parts / sizeof run_screen_parts[0]; index++) {
        if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_put_part(draw, &run_screen_parts[index]);
    }
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_data(draw, draw->state);
    return step_rc;
}

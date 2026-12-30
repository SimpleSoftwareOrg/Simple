#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/publish/publish.h"

static const char publish_part[] = "Part of #";
static const char publish_written[] = "Written by an agent of the software factory, run ";
static const char publish_unread[] = " No person has reviewed it yet.\n\n";
static const char publish_files[] = "Files changed: ";
static const char publish_fence[] = "~~~\n";
static const char publish_claims[] = "Reported by the agent, not verified:\n\n";
static const char publish_answers[] = "Done items as the agent answers them; its own words, not checked by the factory:\n\n";
static const char publish_gap[] = "\n\n";
static const char publish_line[] = "\n";
static const char publish_stop[] = ".";
static const char publish_added[] = " (+";
static const char publish_removed[] = ", -";
static const char publish_closed[] = ")\n\n";
static const char publish_more[] = " more)\n";
static const char publish_open[] = "(";
static const char publish_title_key[] = "title";
static const char publish_head_key[] = "head";
static const char publish_base_key[] = "base";
static const char publish_body_key[] = "body";
static const char publish_base[] = "main";
enum { WORD_OTHER = 0, WORD_PASSED, WORD_FAILED };

static const char *const publish_words[] = {[WORD_OTHER] = "other ", [WORD_PASSED] = "passed ", [WORD_FAILED] = "failed "};

static const char publish_end_time[] = "The run was stopped at its time limit; the agent did not finish.";
static const char publish_end_order[] = "The run was stopped by order; the agent did not finish.";
static const char publish_end_lost[] = "The run was cut off by a restart of the factory; the agent did not finish.";
static const char publish_end_failed[] = "The run failed; the agent did not finish.";

const char *publish_unfinished(uint8_t outcome, uint8_t cause) {
    if (cause == RUN_AGENT_CAUSE_STOPPED) return publish_end_order;
    if (cause == RUN_AGENT_CAUSE_LOST) return publish_end_lost;
    if (outcome == RUN_AGENT_TIMEOUT) return publish_end_time;
    return outcome == 0u || outcome == RUN_AGENT_SUCCESS ? NULL : publish_end_failed;
}

static void put_text(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_part(core_buf_t *into, uint32_t issue) {
    put_text(into, publish_part);
    core_buf_put_u64(into, issue);
    put_text(into, publish_stop);
    put_text(into, publish_gap);
}

static void put_written(core_buf_t *into, uint64_t run_id) {
    put_text(into, publish_written);
    core_buf_put_u64(into, run_id);
    put_text(into, publish_stop);
}

static void put_more(core_buf_t *into, uint32_t all, uint32_t shown) {
    if (all <= shown) return;
    put_text(into, publish_open);
    core_buf_put_u64(into, all - shown);
    put_text(into, publish_more);
}

static uint32_t rows_of(const patch_sum *sum) {
    uint32_t rows = 0;
    for (uint32_t index = 0; index < sum->rows_bytes; index++) rows += sum->rows[index] == '\n' ? 1u : 0u;
    return rows;
}

static void put_files(core_buf_t *into, const patch_sum *sum) {
    put_text(into, publish_files);
    core_buf_put_u64(into, sum->files);
    put_text(into, publish_added);
    core_buf_put_u64(into, sum->added);
    put_text(into, publish_removed);
    core_buf_put_u64(into, sum->removed);
    put_text(into, publish_closed);
    put_text(into, publish_fence);
    core_buf_put(into, sum->rows, sum->rows_bytes);
    put_more(into, sum->files, rows_of(sum));
    put_text(into, publish_fence);
    put_text(into, publish_line);
}

static const char *word_of(uint8_t result) {
    if (result == REPORT_PASSED) return publish_words[WORD_PASSED];
    return result == REPORT_FAILED ? publish_words[WORD_FAILED] : publish_words[WORD_OTHER];
}

static void put_checks(core_buf_t *into, const report *agent) {
    uint32_t shown = agent->checks < REPORT_CHECKS ? agent->checks : REPORT_CHECKS;
    put_text(into, publish_claims);
    put_text(into, publish_fence);
    for (uint32_t index = 0; index < shown; index++) {
        const report_check *check = &agent->rows[index];
        put_text(into, word_of(check->result));
        core_buf_put(into, check->command, check->len < REPORT_COMMAND ? check->len : REPORT_COMMAND);
        put_text(into, publish_line);
    }
    put_more(into, agent->checks, shown);
    put_text(into, publish_fence);
}

static void put_end(core_buf_t *into, const char *unfinished) {
    if (unfinished == NULL) return;
    put_text(into, unfinished);
    put_text(into, publish_gap);
}

static void put_done(core_buf_t *into, const report *agent) {
    if (agent == NULL || agent->done_notes == 0u) return;
    put_text(into, publish_line);
    put_text(into, publish_answers);
    put_text(into, publish_fence);
    core_buf_put(into, agent->done, agent->done_bytes);
    put_more(into, agent->done_all, agent->done_shown);
    put_text(into, publish_fence);
}

static void put_agent(core_buf_t *into, const report *agent) {
    char line[REPORT_LINE];
    core_buf_put(into, line, report_line(agent, line, sizeof line));
    put_text(into, publish_line);
    if (agent == NULL || agent->checks == 0u) return;
    put_text(into, publish_line);
    put_checks(into, agent);
}

size_t publish_message(const publish_card *card, char *text, size_t cap) {
    char title[PUBLISH_TITLE_MAX + 1];
    core_buf_t message;
    size_t len = publish_title(card, title, sizeof title);
    if (len == 0u || !core_buf_init(&message, text, cap)) return 0;
    core_buf_put(&message, title, len);
    put_text(&message, publish_gap);
    put_part(&message, card->issue);
    put_written(&message, card->run_id);
    put_text(&message, publish_line);
    return core_buf_overflow(&message) ? 0u : core_buf_len(&message);
}

static size_t body_of(const publish_card *card, publish_room *room) {
    core_buf_t body;
    if (!core_buf_init(&body, room->body, sizeof room->body)) return 0;
    put_part(&body, card->issue);
    put_written(&body, card->run_id);
    put_text(&body, publish_unread);
    put_files(&body, card->sum);
    put_end(&body, card->unfinished);
    put_agent(&body, card->agent);
    put_done(&body, card->agent);
    return core_buf_overflow(&body) ? 0u : core_buf_len(&body);
}

static size_t head_of(const publish_card *card, char *text, size_t cap) {
    core_str_t prefix = core_str_from_cstr(publish_branch_prefix);
    core_buf_t head;
    char name[PUBLISH_NAME_MAX];
    size_t len = publish_name(card, name, sizeof name);
    if (len == 0u || !core_buf_init(&head, text, cap)) return 0;
    core_buf_put_str(&head, prefix);
    core_buf_put(&head, name, len);
    return core_buf_overflow(&head) ? 0u : core_buf_len(&head);
}

static void put_pair(json_writer_t *json, const char *key, core_str_t value) {
    json_w_key(json, core_str_from_cstr(key));
    json_w_string(json, value);
}

size_t publish_request(const publish_card *card, publish_room *room) {
    core_str_t named = {.ptr = room->title, .len = publish_title(card, room->title, sizeof room->title)};
    core_str_t branch = {.ptr = room->head, .len = head_of(card, room->head, sizeof room->head)};
    core_str_t body = {.ptr = room->body, .len = body_of(card, room)};
    core_buf_t text;
    json_writer_t json;
    if (named.len == 0u || branch.len == 0u || body.len == 0u) return 0;
    if (!core_buf_init(&text, room->text, sizeof room->text) || !json_w_init(&json, &text)) return 0;
    json_w_begin_object(&json);
    put_pair(&json, publish_title_key, named);
    put_pair(&json, publish_head_key, branch);
    put_pair(&json, publish_base_key, core_str_from_cstr(publish_base));
    put_pair(&json, publish_body_key, body);
    json_w_end_object(&json);
    return json_w_done(&json) ? core_buf_len(&text) : 0u;
}

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/src/order_part.h"

enum { MACHINES_NAMED = 31 };

_Static_assert((uint32_t)BUILDASK_NAME_BYTES <= (uint32_t)LANDING_NAME_BYTES_MOST, "a name of an answer fits into a record");

typedef struct judged {
    uint8_t verdict;
    uint8_t reason;
} judged;

static uint32_t capped(uint64_t value) {
    return value < UINT32_MAX ? value & UINT32_MAX : UINT32_MAX;
}

static core_str_t stored_text(const order_step *step, const uint8_t digest[LANDING_DIGEST_BYTES], uint32_t length) {
    uint32_t bytes = 0;
    const unsigned char *text = ev_view_blob(step->view, digest, &bytes);
    if (text == NULL || bytes != length) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)text, bytes};
}

static bool read_answer(const order_step *step, const landing_answer_came *event) {
    core_str_t text = stored_text(step, event->answer, event->answer_bytes);
    return event->what == LANDING_CAME_ANSWER && text.len != 0 && buildask_answer_read(text, &step->scratch->answer);
}

static void tell(const order_step *step, const landing_told *event, const order_reds *reds) {
    ev_bytes tail = {.bytes = (const unsigned char *)reds->rows, .len = core_at_most_u32(event->named * sizeof reds->rows[0], sizeof reds->rows)};
    order_put_tail(step->out, order_emit_told(step->out, event, tail.len), tail);
    order_book_on_told(step->after, step->head, event);
}

static landing_told begin_told(const order_line *line, uint8_t verdict) {
    return (landing_told){.build = line->now.build, .project = line->project, .verdict = verdict};
}

void order_tell_silence(const order_step *step, const order_line *line) {
    static const order_reds nothing;
    landing_told event = begin_told(line, LANDING_VERDICT_NO_ANSWER);
    tell(step, &event, &nothing);
}

static void tell_fault(const order_step *step, const order_line *line, const landing_answer_came *event) {
    static const order_reds nothing;
    landing_told told = begin_told(line, LANDING_VERDICT_MACHINE_FAULT);
    if (event->answer_bytes == 0 || event->what == LANDING_CAME_WITHDRAWN) { order_tell_silence(step, line); return; }
    memcpy(told.answer, event->answer, sizeof told.answer);
    told.answer_bytes = event->answer_bytes;
    tell(step, &told, &nothing);
}

static void fill_told(const order_step *step, const landing_answer_came *event, landing_told *told) {
    const buildask_answer *answer = &step->scratch->answer;
    told->required = capped(answer->required);
    told->seen = capped(answer->covered);
    told->took_ms = capped(answer->ended_ms);
    uint8_t level = told->level;
    if (core_narrow_u8(answer->level, &level)) told->level = level;
    told->answer_bytes = event->answer_bytes;
    memcpy(told->answer, event->answer, sizeof told->answer);
    if (event->log_bytes != 0) memcpy(told->log, event->log, sizeof told->log);
    told->log_bytes = event->log_bytes;
    if (answer->machine == 0 || answer->machine > MACHINES_NAMED) return;
    told->machine = capped(answer->machine);
    told->machines = 1;
}

static uint64_t key_of(core_str_t name) {
    uint8_t digest[LANDING_DIGEST_BYTES];
    uint64_t key = 0;
    if (!sha256_of(name.ptr, name.len, digest)) return 1;
    memcpy(&key, digest, sizeof key);
    return key == 0 ? 1 : key;
}

static uint32_t name_check(const order_step *step, uint32_t project, core_str_t name) {
    uint16_t name_bytes = 0;
    if (!core_narrow_u16(name.len, &name_bytes)) return 0;
    landing_check_named event = {.key = key_of(name), .project = project, .name_bytes = name_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)name.ptr, .len = event.name_bytes};
    event.check = order_check_of(step->after, event.key, project);
    if (event.check != 0) return event.check;
    event.check = step->after->newest_check + 1;
    order_put_tail(step->out, order_emit_check_named(step->out, &event, tail.len), tail);
    order_book_on_check_named(step->after, step->head, &event);
    return event.check;
}

static void add_red(const order_step *step, const order_line *line, order_reds *reds, core_str_t name) {
    reds->count++;
    if (reds->named >= ORDER_REDS_MOST || name.len == 0) return;
    if (reds->named == 0) reds->first = name;
    reds->rows[reds->named] = (landing_red){.check = name_check(step, line->project, name)};
    reds->named++;
}

void order_name_reds(const order_step *step, const order_line *line, order_reds *reds) {
    const buildask_answer *answer = &step->scratch->answer;
    memset(reds, 0, sizeof *reds);
    for (uint64_t index = 0; index < answer->red && index < BUILDASK_REDS; index++) add_red(step, line, reds, answer->reds[index].name);
    for (uint64_t index = 0; index < answer->check_count && index < BUILDASK_CHECKS; index++) {
        bool counts = line->now.stage == ORDER_HOSTED || answer->checks[index].why != BUILDASK_TRIAL;
        if (counts && answer->checks[index].said == BUILDASK_CHECK_RED) add_red(step, line, reds, answer->checks[index].name);
    }
    if (answer->red > BUILDASK_REDS) reds->count += capped(answer->red - BUILDASK_REDS);
}

static uint8_t word_of(landproof_result result) {
    static const uint8_t words[] = {
        [LANDPROOF_MISSING] = LANDING_VERDICT_MACHINE_FAULT, [LANDPROOF_GREEN] = LANDING_VERDICT_GREEN,
        [LANDPROOF_RED_ALL_CLEARED] = LANDING_VERDICT_MACHINE_FAULT, [LANDPROOF_RED] = LANDING_VERDICT_RED,
        [LANDPROOF_OTHER_QUESTION] = LANDING_VERDICT_OTHER_QUESTION, [LANDPROOF_NOT_PROVEN] = LANDING_VERDICT_NOT_PROVEN,
        [LANDPROOF_MACHINE_FAULT] = LANDING_VERDICT_MACHINE_FAULT, [LANDPROOF_LOWER_LEVEL] = LANDING_VERDICT_LOWER_LEVEL};
    return words[result];
}

static judged judge(const order_step *step, const order_line *line) {
    order_scratch *scratch = step->scratch;
    buildask_engine engine = {.engine_class = BUILDASK_JUDGE};
    buildask_rules rules = {.engines = &engine, .engine_count = 1};
    landproof_ask ask = {.question = &scratch->question, .order = &scratch->build, .rules = &rules, .answer = &scratch->answer,
                         .number = line->now.build, .level = BUILDASK_SHARED_MACHINE};
    landproof_view view;
    memcpy(engine.engine.bytes, scratch->question.program_ahead.bytes, sizeof engine.engine.bytes);
    memcpy(rules.image.bytes, scratch->question.image_ahead.bytes, sizeof rules.image.bytes);
    memset(&scratch->proof, 0, sizeof scratch->proof);
    landproof_judge(&scratch->proof, &ask, &scratch->struck, &view);
    judged said = {.verdict = word_of(view.result)};
    uint8_t reason = BUILDASK_NOT_CLAIMED;
    if (said.verdict == LANDING_VERDICT_NOT_PROVEN) {
        said.reason = view.reason != 0 && core_narrow_u8(view.reason, &reason) ? reason : BUILDASK_NOT_CLAIMED;
    }
    return said;
}

static uint64_t checks_that_ran(const buildask_answer *answer) {
    uint64_t count = 0;
    for (uint64_t index = 0; index < answer->check_count && index < BUILDASK_CHECKS; index++) {
        const buildask_check_row *row = &answer->checks[index];
        count += row->why != BUILDASK_TRIAL;
    }
    return count;
}

static judged judge_more(const order_step *step, judged said) {
    const buildask_answer *answer = &step->scratch->answer;
    uint64_t required = step->scratch->question.required_checks_ahead;
    if (said.verdict != LANDING_VERDICT_GREEN) return said;
    if (checks_that_ran(answer) < required) return (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING};
    return answer->not_covered.len != 0 ? (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED} : said;
}

static void send_back(const order_step *step, const order_line *line) {
    const order_reds *reds = &step->scratch->reds;
    landing_left event = {.check = reds->rows[0].check, .reds = 1, .why = LANDING_LEFT_RED, .costs = 1};
    if (!order_holds(step->after, line)) return;
    order_leave(step, order_change_of(step->after, line->now.change), &event, reds->first);
}

static uint32_t rows_that_say(const buildask_answer *answer, uint32_t said) {
    uint32_t count = 0;
    for (uint64_t index = 0; index < answer->check_count && index < BUILDASK_CHECKS; index++) count += answer->checks[index].said == said;
    return count;
}

static judged judge_hosted(const buildask_answer *answer, const order_project *settings) {
    if (answer->verdict == BUILDASK_MACHINE_FAULT) return (judged){.verdict = LANDING_VERDICT_MACHINE_FAULT};
    if (answer->red != 0 || rows_that_say(answer, BUILDASK_CHECK_RED) != 0) return (judged){.verdict = LANDING_VERDICT_RED};
    if (answer->required == 0) return (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOTHING_REQUIRED};
    bool all_ran = rows_that_say(answer, BUILDASK_CHECK_DID_NOT_RUN) == 0;
    if (!all_ran || answer->required < settings->hosted_checks) return (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING};
    if (answer->covered != answer->required || answer->not_covered.len != 0) return (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED};
    if (answer->verdict != BUILDASK_GREEN) return (judged){LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_CLAIMED};
    return (judged){.verdict = LANDING_VERDICT_GREEN};
}

static bool read_hosted(const order_step *step, const order_line *line, const landing_answer_came *event, judged *said) {
    const order_project *settings = order_settings(step->seen.projects, line->project);
    const buildask_answer *answer = &step->scratch->answer;
    if (settings == NULL || !read_answer(step, event)) return false;
    if (memcmp(answer->key.bytes, line->now.key, sizeof line->now.key) != 0) return false;
    *said = judge_hosted(answer, settings);
    return true;
}

static bool read_build(const order_step *step, const order_line *line, const landing_answer_came *event, judged *said) {
    core_str_t text = {line->now.text, line->now.text_bytes};
    if (!order_make_build(step, line, text) || !read_answer(step, event)) return false;
    *said = judge_more(step, judge(step, line));
    return true;
}

static bool judge_build(const order_step *step, const order_line *line, const landing_answer_came *event, judged *said) {
    order_reds *reds = &step->scratch->reds;
    memset(reds, 0, sizeof *reds);
    bool hosted = line->now.stage == ORDER_HOSTED;
    if (hosted ? !read_hosted(step, line, event, said) : !read_build(step, line, event, said)) return false;
    if (said->verdict != LANDING_VERDICT_RED) return true;
    order_name_reds(step, line, reds);
    return reds->named != 0;
}

static void take_build(const order_step *step, const order_line *line, const landing_answer_came *event) {
    order_reds *reds = &step->scratch->reds;
    judged said = {0};
    if (!judge_build(step, line, event, &said)) {
        tell_fault(step, line, event);
        return;
    }
    landing_told told = begin_told(line, said.verdict);
    fill_told(step, event, &told);
    told.reason = said.reason;
    told.reds = reds->count;
    told.named = core_at_most_u8(reds->named, ORDER_REDS_MOST);
    for (uint32_t index = 0; index < reds->named; index++) reds->rows[index].machine = told.machine;
    tell(step, &told, reds);
    if (said.verdict == LANDING_VERDICT_RED) send_back(step, line);
}

typedef struct two_lists {
    core_str_t tree;
    core_str_t ahead;
} two_lists;

static bool put_digest(uint8_t into[LANDING_DIGEST_BYTES], core_str_t list) {
    memset(into, 0, LANDING_DIGEST_BYTES);
    return list.len == 0 || sha256_of(list.ptr, list.len, into);
}

static bool fill_listed(const order_step *step, const order_line *line, const two_lists *lists) {
    const order_project *settings = order_settings(step->seen.projects, line->project);
    landing_listed *into = &step->scratch->listed;
    if (settings == NULL) return false;
    *into = (landing_listed){.build = line->now.build, .checks = settings->checks, .checks_ahead = settings->checks,
                             .id_bytes = line->id_bytes, .tree_kind = LANDING_TREE_GIT, .count = order_count_names(lists->tree)};
    memcpy(into->tree, line->now.tree, sizeof into->tree);
    memcpy(into->rules, settings->rules, sizeof into->rules);
    memcpy(into->image, settings->image, sizeof into->image);
    memcpy(into->program, settings->program, sizeof into->program);
    memcpy(into->judge, settings->judge, sizeof into->judge);
    return put_digest(into->targets, lists->tree) && put_digest(into->ahead_targets, lists->ahead);
}

static bool split_lists(core_str_t text, two_lists *into) {
    core_str_t line_end = core_str_from_cstr("\n");
    core_str_t rest = {NULL, 0};
    if (!core_str_split_once(text, line_end, &into->tree, &rest)) return false;
    if (!core_str_split_once(rest, line_end, &into->ahead, &rest)) return false;
    return rest.len == 0 && (into->tree.len == 0 || order_count_names(into->tree) != 0);
}

static bool read_lists(const order_step *step, const order_line *line, const landing_answer_came *event) {
    two_lists lists;
    core_str_t text = stored_text(step, event->answer, event->answer_bytes);
    if (event->what != LANDING_CAME_ANSWER || !split_lists(text, &lists)) return false;
    return order_count_gone(step->scratch, lists.tree, lists.ahead) && fill_listed(step, line, &lists);
}

static void say_listed(const order_step *step, const landing_listed *listed) {
    order_emit_listed(step->out, listed);
    order_book_on_listed(step->after, step->head, listed);
}

static void take_lists(const order_step *step, const order_line *line, const landing_answer_came *event) {
    const landing_listed *listed = &step->scratch->listed;
    core_str_t text = {NULL, 0};
    if (!read_lists(step, line, event) || (listed->count != 0 && !order_write_question(step, line, listed, &text))) {
        tell_fault(step, line, event);
        return;
    }
    say_listed(step, listed);
    bool goes_on = order_holds(step->after, line) && order_next(&step->seen, line) == ORDER_ASKS_LISTS;
    if (goes_on) order_ask_build(step, line, text);
}

void order_take_answer(const order_step *step, const order_line *line, const landing_answer_came *event) {
    if (memcmp(event->key, line->now.key, sizeof event->key) != 0) return;
    if (line->now.stage == ORDER_LISTS) take_lists(step, line, event);
    else take_build(step, line, event);
}

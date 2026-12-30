#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

#include <stdlib.h>
#include <string.h>

static void require(bool holds) {
    if (!holds) abort();
}

void explorebook_test_fill_digest(uint8_t digest[EXPLORE_DIGEST_BYTES], uint8_t mark) {
    memset(digest, mark == 0 ? 1 : mark, EXPLORE_DIGEST_BYTES);
}

evtest_rc explorebook_test_tick(explorebook_test_run *run, uint32_t sec) {
    clock_tick tick = {.at_s = sec};
    explorebook_test_raw_args raw = {.payload = &tick, .len = sizeof tick, .sec = sec,
                                     .slot = EXPLOREBOOK_BIND_CLOCK_TICK};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_switch(explorebook_test_run *run, const explorebook_test_switch_args *args) {
    explore_switched event = {.answer_to = args->answer_to, .target = args->target, .person = args->person,
                              .is_on = args->is_on, .caller = args->caller};
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_SWITCHED};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_limit(explorebook_test_run *run, const explorebook_test_limit_args *args) {
    explore_limit_set event = {.answer_to = args->answer_to, .limit = args->limit, .person = args->person,
                               .caller = args->caller};
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_LIMIT_SET};
    return explorebook_test_step_raw(run, &raw);
}

static uint8_t low_mark_u8(uint64_t value) {
    static const uint8_t marks[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    return marks[value & 0x0Fu];
}

static uint16_t bounded_len_u16(const char *text, uint16_t cap) {
    uint16_t len = 0;
    if (text == NULL) return 0;
    while (len < cap && text[len] != '\0') len++;
    return len;
}

static void fill_target_digests(explore_target *event, const explorebook_test_target_args *args) {
    explorebook_test_fill_digest(event->app_digest, args->app_first == 0 ? 1u : low_mark_u8(args->app_first));
    if (args->screens_first != 0) explorebook_test_fill_digest(event->screens_digest, low_mark_u8(args->screens_first));
}

static void fill_target_meta(explore_target *event, const explorebook_test_target_args *args, uint16_t name_len) {
    event->version = args->version;
    event->good_version = args->good_version;
    event->app_first = args->app_first;
    event->screens_first = args->screens_first;
    event->target = args->target;
    event->project = args->project;
    event->name_bytes = name_len;
    event->rank = args->rank;
    event->kind = args->kind;
    event->is_on = args->is_on;
    event->live = args->live;
    event->why = EXPLORE_TARGET_FIRST_SEEN;
}

evtest_rc explorebook_test_target(explorebook_test_run *run, const explorebook_test_target_args *args) {
    explore_target event;
    uint16_t name_len = bounded_len_u16(args->name, EXPLORE_NAME_MOST);
    memset(&event, 0, sizeof event);
    fill_target_meta(&event, args, name_len);
    fill_target_digests(&event, args);
    memcpy(run->buf, &event, sizeof event);
    memcpy(run->buf + sizeof event, args->name, name_len);
    explorebook_test_raw_args raw = {.payload = run->buf, .len = EXPLORE_TARGET_BYTES + name_len,
                                     .sec = run->now_s + 1, .slot = EXPLOREBOOK_BIND_TARGET};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_judged(explorebook_test_run *run, const explorebook_test_judged_args *args) {
    uint32_t tail_bytes = (uint32_t)args->count * sizeof(explore_judged_row);
    explore_judged event = {.version = args->version, .target = args->target, .hour = 1,
                            .count = args->count, .node = 1};
    memcpy(run->buf, &event, sizeof event);
    memcpy(run->buf + sizeof event, args->rows, tail_bytes);
    explorebook_test_raw_args raw = {.payload = run->buf, .len = sizeof event + tail_bytes,
                                     .sec = run->now_s + 1, .slot = EXPLOREBOOK_BIND_JUDGED};
    return explorebook_test_step_raw(run, &raw);
}

static void fill_found_digests(explore_found *event, const explorebook_version_row *ver, uint8_t way) {
    explorebook_test_fill_digest(event->app_digest, 2);
    if (way < EXPLORE_WAY_RANDOM_INPUT && (ver == NULL || ver->has_screen != 0)) {
        explorebook_test_fill_digest(event->screens_digest, 3);
        event->generator = 1;
    }
    if (way == EXPLORE_WAY_OLD_AND_NEW) explorebook_test_fill_digest(event->old_digest, 4);
    explorebook_test_fill_digest(event->list_digest, 5);
}

static void fill_found_meta(explore_found *event, const explorebook_test_found_args *args, uint16_t rule_len) {
    event->version = args->version;
    event->seed = 42;
    event->cause = args->cause;
    event->rule_part = args->rule_part;
    event->spent_ms = 1000;
    event->list_bytes = 256;
    event->steps = args->steps;
    event->target = args->target;
    event->node = 1;
    event->rule_number = args->rule_number;
    event->rule_bytes = rule_len;
    event->rule_family = args->rule_family;
    event->way = args->way;
}

uint64_t explorebook_test_found(explorebook_test_run *run, const explorebook_test_found_args *args) {
    explore_found event;
    uint16_t rule_len = bounded_len_u16(args->rule_text, EXPLORE_RULE_MOST);
    uint64_t seq = evtest_next_seq(&run->kit.bench);
    memset(&event, 0, sizeof event);
    fill_found_meta(&event, args, rule_len);
    fill_found_digests(&event, explorebook_find_version(explorebook_test_book(run), args->version), args->way);
    memcpy(run->buf, &event, sizeof event);
    memcpy(run->buf + sizeof event, args->rule_text, rule_len);
    explorebook_test_raw_args raw = {.payload = run->buf, .len = EXPLORE_FOUND_BYTES + rule_len,
                                     .sec = run->now_s + 1, .slot = EXPLOREBOOK_BIND_FOUND};
    return explorebook_test_step_raw(run, &raw) == EVTEST_OK ? seq : 0;
}

evtest_rc explorebook_test_found_again(explorebook_test_run *run, const explorebook_test_again_args *args) {
    explore_found_again event = {.version = args->version, .cause = args->cause, .target = args->target,
                                 .hour = 1, .times = args->times, .node = 1};
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_FOUND_AGAIN};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_checked(explorebook_test_run *run, const explorebook_test_checked_args *args) {
    explore_checked event;
    memset(&event, 0, sizeof event);
    event.find = args->find;
    event.end = args->end;
    event.node = 1;
    if (args->end == EXPLORE_END_ALL_RUNS) {
        event.cause = args->cause;
        event.processor_ms = 5000;
        explorebook_test_fill_digest(event.list_digest, args->digest_mark == 0 ? 7 : args->digest_mark);
        event.list_bytes = args->list_bytes == 0 ? 128 : args->list_bytes;
        event.steps = args->steps;
        event.runs = args->runs;
        event.came_back = args->came_back;
        event.finished = args->finished;
    }
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_CHECKED};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_close_case(explorebook_test_run *run, const explorebook_test_closed_args *args) {
    explore_case_closed event = {.case_number = args->case_number, .version = args->version, .cause = args->cause,
                                 .app_first = args->app_first, .screens_first = args->screens_first,
                                 .good_version = args->good_version, .said = args->said, .target = args->target,
                                 .project = args->project, .person = args->person, .how = args->how,
                                 .quiet = args->quiet};
    if (args->said == 0) event.item = (explore_item_key){.seq = 5000, .cluster = 1, .epoch = 1};
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_CASE_CLOSED};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_rule_named(explorebook_test_run *run, const explorebook_test_named_args *args) {
    uint16_t rule_len = bounded_len_u16(args->rule_text, EXPLORE_RULE_MOST);
    uint16_t sentence_len = bounded_len_u16(args->sentence, EXPLORE_SENTENCE_MOST);
    explore_rule_named event = {.rule_part = args->rule_part, .version = args->version,
                                .target = args->rule_family == EXPLORE_FAMILY_APP ? args->target : 0,
                                .rule_number = args->rule_number, .rule_bytes = rule_len,
                                .sentence_bytes = sentence_len, .rule_family = args->rule_family,
                                .ended = args->ended};
    memcpy(run->buf, &event, sizeof event);
    memcpy(run->buf + sizeof event, args->rule_text, rule_len);
    if (sentence_len > 0) memcpy(run->buf + sizeof event + rule_len, args->sentence, sentence_len);
    explorebook_test_raw_args raw = {.payload = run->buf, .len = EXPLORE_RULE_NAMED_BYTES + rule_len + sentence_len,
                                     .sec = run->now_s + 1, .slot = EXPLOREBOOK_BIND_RULE_NAMED};
    return explorebook_test_step_raw(run, &raw);
}

evtest_rc explorebook_test_rule_said(explorebook_test_run *run, const explorebook_test_said_args *args) {
    bool is_right = args->say == EXPLORE_SAY_RIGHT;
    explore_rule_said event = {.rule_part = is_right ? 0 : args->rule_part, .case_number = args->case_number,
                               .answer_to = args->answer_to,
                               .target = args->rule_family == EXPLORE_FAMILY_APP ? args->target : 0,
                               .person = args->person, .rule_number = is_right ? 0 : args->rule_number,
                               .rule_family = is_right ? 0 : args->rule_family, .say = args->say,
                               .caller = args->caller};
    if (args->with_reason != 0) {
        event.reason_bytes = 32;
        explorebook_test_fill_digest(event.reason_digest, 9);
        event.reason_seal = 1;
    }
    explorebook_test_raw_args raw = {.payload = &event, .len = sizeof event, .sec = run->now_s + 1,
                                     .slot = EXPLOREBOOK_BIND_RULE_SAID};
    return explorebook_test_step_raw(run, &raw);
}

void explorebook_test_promote_rule(explorebook_test_run *run, uint64_t version, const explorebook_rule_ref *ref) {
    explore_judged_row row = {.rule_part = ref->rule_part, .times = 1000, .rule_number = ref->rule_number,
                              .rule_family = ref->rule_family, .state = EXPLORE_RULE_LOOKED};
    explorebook_test_judged_args args = {.version = version, .target = ref->target, .rows = &row, .count = 1};
    require(explorebook_test_judged(run, &args) == EVTEST_OK);
}

uint64_t explorebook_test_open_simple_case(explorebook_test_run *run, const explorebook_test_simple_case_args *args) {
    const explorebook_version_row *ver = explorebook_find_version(explorebook_test_book(run), args->version);
    uint8_t way = (ver != NULL && ver->has_screen == 0) ? EXPLORE_WAY_RANDOM_INPUT : EXPLORE_WAY_USED;
    explorebook_test_found_args find_args = {.version = args->version, .cause = args->cause,
                                             .rule_part = args->rule_part, .target = args->target, .steps = 20,
                                             .rule_number = args->rule_number, .rule_family = args->rule_family,
                                             .way = way, .rule_text = "rule_check"};
    uint64_t find_seq = explorebook_test_found(run, &find_args);
    explorebook_test_checked_args chk = {.find = find_seq, .cause = args->cause, .steps = 4, .runs = args->runs,
                                         .came_back = args->came_back, .end = EXPLORE_END_ALL_RUNS, .finished = 1,
                                         .digest_mark = 11, .list_bytes = 222};
    uint32_t before = explorebook_test_count_slot(run, EXPLOREBOOK_BIND_CASE_OPENED);
    static explorebook_test_opened_out out;
    if (explorebook_test_checked(run, &chk) != EVTEST_OK) return 0;
    if (explorebook_test_count_slot(run, EXPLOREBOOK_BIND_CASE_OPENED) == before) return 0;
    return explorebook_test_last_opened(run, &out) ? out.head.seq : 0;
}

void explorebook_test_open_base(explorebook_test_run *run, const explorebook_test_target_args *first,
                                const explorebook_test_target_args *second) {
    explorebook_test_switch_args sw_args = {.answer_to = 1, .target = 0, .person = 1, .is_on = 1,
                                            .caller = EXPLORE_CALLER_PERSON};
    require(explorebook_test_open(run));
    require(explorebook_test_start(run, 1, 1798100000) == EVTEST_OK);
    require(explorebook_test_switch(run, &sw_args) == EVTEST_OK);
    require(first == NULL || explorebook_test_target(run, first) == EVTEST_OK);
    require(second == NULL || explorebook_test_target(run, second) == EVTEST_OK);
}

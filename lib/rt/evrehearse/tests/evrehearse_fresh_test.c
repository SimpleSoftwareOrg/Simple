#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evrehearse/tests/rehearse_kit.h"
#include "lib/rt/evrehearse/tests/rehearse_sign.h"

enum { ASKS = 3, LIVES = 2, AMOUNT = 40, GUARD_BYTE = 0x5A };

typedef struct sign_seen {
    uint32_t only_fresh;
    uint32_t only_beside;
    uint32_t unanswered;
    uint32_t others;
    uint32_t taken;
    uint32_t not_taken;
    uint32_t talked;
    uint32_t strangers;
    evrehearse_place last;
} sign_seen;

static sign_seen seen;
static evrehearse_kind many[SIGN_FRESH_KINDS];

static const evrehearse_report *report_of(void) {
    return &rehearse_kit_done()->report;
}

static const evrehearse_row *row_at(uint16_t system, uint16_t kind) {
    return evrehearse_row_of(&rehearse_kit_done()->run, system, kind);
}

static bool one_life(sign_text text, uint16_t mode) {
    host_setup setup;
    bool good;
    rehearse_sign_set(text);
    setup = kit_setup(&rehearse_sign_app);
    good = host_open(&setup) && host_run_idle();
    for (uint32_t index = 0; good && index < ASKS; index++) {
        kit_ask ask = kit_ask_of(index + 1u, AMOUNT, mode);
        good = host_push(&ask) && host_run_idle();
    }
    host_close();
    return good;
}

static bool past_of(sign_text text, uint16_t mode) {
    bool good = replay_kit_start();
    for (uint32_t life = 0; good && life < LIVES; life++) good = one_life(text, mode);
    return good;
}

static bool is_sign(const rawfile_record *record) {
    uint16_t kind = record->head.kind;
    if (record->system == SHOP + 1u) return kind == SHOP_ROW || kind == SHOP_VERDICT;
    return kind == HALL_ROW || kind == HALL_VERDICT;
}

static void count_verdicts(const evrehearse_step *step) {
    rawfile_record record;
    sign_verdict verdict;
    for (uint32_t place = 0; place < step->talk_bytes; place += record.size) {
        if (!rawfile_parse(step->talk + place, step->talk_bytes - place, place, &record)) return;
        seen.talked++;
        seen.strangers += is_sign(&record) ? 0 : 1;
        if (record.system != HALL + 1u || record.head.kind != HALL_VERDICT) continue;
        memcpy(&verdict, record.payload, sizeof verdict);
        seen.taken += verdict.taken != 0 ? 1 : 0;
        seen.not_taken += verdict.taken != 0 ? 0 : 1;
    }
}

static bool sign_judge(void *context, const evrehearse_step *step) {
    (void)context;
    seen.last = step->place;
    count_verdicts(step);
    seen.only_fresh += step->place.why == EVREHEARSE_ONLY_FRESH ? 1 : 0;
    seen.only_beside += step->place.why == EVREHEARSE_ONLY_BESIDE ? 1 : 0;
    seen.unanswered += step->place.why == EVREHEARSE_NO_ANSWER ? 1 : 0;
    if (step->place.why == EVREHEARSE_ONLY_FRESH || step->place.why == EVREHEARSE_ONLY_BESIDE) return true;
    seen.others++;
    return false;
}

static const evrehearse_judge_ops sign_judge_ops = {.judge = sign_judge};

static evrehearse_rc rehearse_with(sign_text text, uint32_t kinds) {
    evrehearse_config config;
    rehearse_sign_set(text);
    config = rehearse_kit_config(&rehearse_sign_app);
    memset(&seen, 0, sizeof seen);
    config.judge = &sign_judge_ops;
    config.kinds = rehearse_sign_kinds;
    config.kind_count = kinds;
    return rehearse_kit_run(&config);
}

static void t_the_same_text_has_no_difference(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_OLD, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
    CHECK_EQ_U64(test, report_of()->counts.fresh, 2);
    CHECK_EQ_U64(test, row_at(HALL, HALL_ROW)->counts.fresh, 1);
    CHECK_EQ_U64(test, row_at(SHOP, SHOP_VERDICT)->counts.fresh, 1);
    CHECK_EQ_U64(test, row_at(HALL, HALL_ROW)->counts.steps, 0);
    CHECK(test, !rehearse_kit_silent(HALL, "sign.row", "sign.hall"));
}

static void t_without_the_list_a_new_text_hides_every_answer(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_NEW, 0), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.wrong, LIVES * ASKS);
}

static void t_a_new_text_is_one_difference_and_every_answer_is_judged(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_NEW, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, seen.taken, 1);
    CHECK_EQ_U64(test, seen.talked, 4);
    CHECK_EQ_U64(test, seen.strangers, 0);
    CHECK_EQ_U64(test, seen.others, 0);
    CHECK_EQ_U64(test, seen.last.kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, seen.last.record, 1);
    CHECK_EQ_U64(test, seen.last.made_record, 1);
    CHECK_EQ_U64(test, seen.last.beside, 0);
    CHECK_EQ_U64(test, report_of()->dropped + report_of()->unjudged, 0);
    CHECK_EQ_U64(test, report_of()->counts.wanted, 1);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
    CHECK_EQ_U64(test, report_of()->unanswered, 0);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.same, LIVES * ASKS);
}

static bool past_that_waits(sign_text text, uint16_t mode) {
    host_setup setup;
    kit_ask first = kit_ask_of(1, AMOUNT, mode);
    kit_ask second = kit_ask_of(2, AMOUNT, mode);
    bool good = replay_kit_start();
    rehearse_sign_set(text);
    setup = kit_setup(&rehearse_sign_app);
    good = good && host_open(&setup) && host_push(&first) && host_run_idle() && host_push(&second) && host_run_idle();
    host_close();
    return good;
}

static void t_a_past_that_waited_for_its_answer_may_differ_beside_it(ctest_t *test) {
    CHECK(test, past_that_waits(SIGN_OLD, ASK_REFUSE_THERE));
    CHECK_EQ_I64(test, rehearse_with(SIGN_OLD, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_beside, 1);
    CHECK_EQ_U64(test, seen.last.beside, 1);
    CHECK_EQ_U64(test, seen.only_fresh, 0);
    CHECK_EQ_U64(test, seen.others, 0);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.same, 1);
    CHECK(test, past_that_waits(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_OLD, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_beside, 0);
    CHECK_EQ_U64(test, seen.others, 1);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_BYTES);
    CHECK_EQ_U64(test, report_of()->first_wrong.record, 2);
    CHECK_EQ_U64(test, report_of()->first_wrong.made_record, 1);
}

static void t_a_record_that_answers_nobody_ends_no_wait(ctest_t *test) {
    CHECK(test, past_that_waits(SIGN_NOTICE, ASK_REFUSE_THERE));
    CHECK_EQ_I64(test, rehearse_with(SIGN_NOTICE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, row_at(SHOP, SHOP_VERDICT)->counts.fresh, 3);
    CHECK_EQ_U64(test, seen.only_beside, 1);
    CHECK_EQ_U64(test, seen.others, 0);
}

static void check_early_asks(ctest_t *test, sign_text text, uint32_t asks, uint32_t beside) {
    host_setup setup;
    kit_ask ask = kit_ask_of(1, AMOUNT, ASK_REFUSE_THERE);
    CHECK(test, replay_kit_start());
    rehearse_sign_set(text);
    setup = kit_setup(&rehearse_sign_app);
    CHECK(test, host_open(&setup));
    for (uint32_t index = 0; index < asks; index++) CHECK(test, host_push(&ask));
    CHECK(test, host_run_idle());
    host_close();
    CHECK_EQ_I64(test, rehearse_with(text, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_beside, beside);
    CHECK_EQ_U64(test, seen.others, 0);
}

static void t_an_answer_on_its_way_is_waited_for(ctest_t *test) {
    check_early_asks(test, SIGN_OLD, ASKS, 3);
    check_early_asks(test, SIGN_TWICE, 8, 5);
    check_early_asks(test, SIGN_AGAIN, 8, 4);
}

static void t_a_difference_beside_is_wrong_when_nobody_waits(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_WAKES, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, seen.only_beside, 0);
    CHECK_EQ_U64(test, report_of()->counts.wrong, LIVES * ASKS + LIVES - 1);
}

static void t_a_wrong_answer_behind_a_new_text_is_found(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_WRONG, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, report_of()->counts.wrong, LIVES * ASKS);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_BYTES);
    CHECK_EQ_U64(test, report_of()->first_wrong.kind, DESK_ASK);
    CHECK_EQ_U64(test, report_of()->first_wrong.byte, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_reply, total));
}

static void t_a_declaration_before_an_answer_moves_no_judgement(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_REFUSE_THERE));
    CHECK_EQ_I64(test, rehearse_with(SIGN_LATE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 2);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.wanted, 1);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.same, LIVES * ASKS - 1);
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_LATE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 1);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_BYTES);
    CHECK_EQ_U64(test, report_of()->first_wrong.record, 1);
    CHECK_EQ_U64(test, report_of()->first_wrong.made_record, 3);
}

static void t_another_cause_beside_a_new_text_is_found(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_REFUSE_THERE));
    CHECK_EQ_I64(test, rehearse_with(SIGN_MOVED, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.wrong, LIVES * ASKS);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_BYTES);
    CHECK_EQ_U64(test, report_of()->first_wrong.record, 2);
    CHECK_EQ_U64(test, report_of()->first_wrong.made_record, 4);
    CHECK_EQ_U64(test, report_of()->first_wrong.byte, RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, cause));
}

static void t_a_text_that_is_not_taken_hides_nothing(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_NOT_TAKEN, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.taken, 0);
    CHECK_EQ_U64(test, seen.not_taken, 1);
    CHECK_EQ_U64(test, report_of()->counts.wrong, LIVES * ASKS + LIVES - 1);
    CHECK_EQ_U64(test, report_of()->unanswered, 0);
}

static void check_unanswered(ctest_t *test, sign_text text) {
    CHECK_EQ_I64(test, rehearse_with(text, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_NO_ANSWER);
    CHECK(test, report_of()->unanswered > 0);
    CHECK_EQ_U64(test, report_of()->counts.wanted, 0);
    CHECK_EQ_U64(test, seen.only_fresh, 0);
    CHECK_EQ_U64(test, seen.unanswered, 0);
}

static void t_a_refused_or_endless_conversation_is_wrong(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    check_unanswered(test, SIGN_BROKEN);
    check_unanswered(test, SIGN_ENDLESS);
}

static void t_the_same_step_without_an_answer_is_counted_and_not_wrong(ctest_t *test) {
    CHECK(test, past_of(SIGN_BROKEN, ASK_REFUSE_THERE));
    CHECK_EQ_I64(test, rehearse_with(SIGN_BROKEN, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->unanswered, 1);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
}

static void t_what_an_import_declared_does_not_count(ctest_t *test) {
    sign_row row = {SIGN_NEW};
    sign_verdict verdict = {SIGN_NEW, 1};
    rawfile_origin origin = {.system = HALL + 1u, .seq = 1, .offset = RAWFILE_HEADER_BYTES};
    CHECK(test, replay_kit_start() && conv_create());
    CHECK(test, conv_event(SHOP, SHOP_ROW, 0, kit_bytes(&row, sizeof row)));
    CHECK(test, conv_received(SHOP, SHOP_VERDICT, &origin, kit_bytes(&verdict, sizeof verdict)));
    CHECK(test, conv_commit() && conv_end_import(2));
    conv_close();
    CHECK(test, one_life(SIGN_NEW, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_NEW, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->imported, 2);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
}

static void t_the_list_does_not_go_with_one_old_version(ctest_t *test) {
    evrehearse_config config = rehearse_kit_config(&rehearse_sign_app);
    config.kinds = rehearse_sign_kinds;
    config.kind_count = SIGN_FRESH_KINDS;
    config.old_version = 1;
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_ARG);
}

static void t_the_run_stays_within_the_memory_it_asks_for(ctest_t *test) {
    evrehearse_config config;
    size_t need = evrehearse_memory_bytes(KIT_GROUP_BYTES);
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    rehearse_sign_set(SIGN_NEW);
    config = rehearse_kit_config(&rehearse_sign_app);
    config.kinds = rehearse_sign_kinds;
    config.kind_count = SIGN_FRESH_KINDS;
    CHECK(test, config.memory_bytes > need);
    memset(config.memory + need, GUARD_BYTE, config.memory_bytes - need);
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    for (size_t place = need; place < config.memory_bytes; place++) {
        if (config.memory[place] != GUARD_BYTE) CHECK_EQ_U64(test, config.memory[place], GUARD_BYTE);
    }
}

static evrehearse_rc run_list(const evrehearse_kind *kinds, uint32_t count) {
    evrehearse_config config = rehearse_kit_config(&rehearse_sign_app);
    config.kinds = kinds;
    config.kind_count = count;
    return rehearse_kit_run(&config);
}

static void t_a_list_that_does_not_hold_is_refused(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, run_list(NULL, 1), EVREHEARSE_ARG);
    CHECK_EQ_I64(test, run_list(rehearse_sign_kinds, 3), EVREHEARSE_ARG);
    CHECK_EQ_I64(test, run_list(rehearse_sign_kinds, 4), EVREHEARSE_DONE);
    memcpy(many, rehearse_sign_kinds, sizeof rehearse_sign_kinds);
    many[SIGN_FRESH_KINDS - 1].use = EVREHEARSE_NO_USE;
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_ARG);
    many[SIGN_FRESH_KINDS - 1] = (evrehearse_kind){SHOP, SHOP_PAID + 1, EVREHEARSE_BESIDE};
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_ARG);
    many[SIGN_FRESH_KINDS - 1] = (evrehearse_kind){HALL + 1, HALL_ROW, EVREHEARSE_BESIDE};
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_ARG);
    many[SIGN_FRESH_KINDS - 1] = many[0];
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_ARG);
    memcpy(many, rehearse_sign_kinds, sizeof rehearse_sign_kinds);
    many[1].use = EVREHEARSE_BESIDE;
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_ARG);
}

static void t_an_own_input_of_a_listed_kind_is_judged(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    memcpy(many, rehearse_sign_kinds, sizeof rehearse_sign_kinds);
    many[SIGN_FRESH_KINDS - 1] = (evrehearse_kind){SHOP, DESK_ASK, EVREHEARSE_FRESH};
    CHECK_EQ_I64(test, run_list(many, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.steps, LIVES * ASKS);
    CHECK_EQ_U64(test, row_at(SHOP, DESK_ASK)->counts.same, LIVES * ASKS);
}

static void t_what_an_answer_sets_off_is_counted_on_both_sides(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_PAYS, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->dropped, 1);
    CHECK_EQ_U64(test, report_of()->unjudged, 0);
    CHECK(test, past_of(SIGN_PAYS, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_OLD, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->dropped, 0);
    CHECK_EQ_U64(test, report_of()->unjudged, 1);
}

static void t_what_another_message_sets_off_is_judged(ctest_t *test) {
    CHECK(test, past_of(SIGN_TELLS, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_TELLS, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, row_at(HALL, HALL_NEWS)->counts.same, LIVES * ASKS);
    CHECK_EQ_U64(test, report_of()->dropped + report_of()->unjudged, 0);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
}

static void t_the_judge_is_told_when_records_beside_differ_too(ctest_t *test) {
    CHECK(test, past_of(SIGN_OLD, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_FAR, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, seen.last.beside, 1);
    CHECK_EQ_I64(test, rehearse_with(SIGN_NO_WAKE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 1);
    CHECK_EQ_U64(test, seen.last.beside, 1);
}

static void t_a_cause_that_moved_between_the_listed_kinds_is_found(ctest_t *test) {
    CHECK(test, past_of(SIGN_BY_ROW, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_BY_WAKE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 0);
    CHECK_EQ_U64(test, seen.others, 1);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_BYTES);
    CHECK_EQ_U64(test, report_of()->first_wrong.byte, RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, cause));
    CHECK(test, past_of(SIGN_BY_WAKE, ASK_FORWARD));
    CHECK_EQ_I64(test, rehearse_with(SIGN_BY_NEXT_WAKE, SIGN_FRESH_KINDS), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, seen.only_fresh, 0);
    CHECK_EQ_U64(test, seen.others, 1);
    CHECK_EQ_U64(test, report_of()->first_wrong.byte, RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, cause));
}

CTEST_SUITE("evrehearse_fresh", {"the_same_text_has_no_difference", t_the_same_text_has_no_difference},
            {"without_the_list_a_new_text_hides_every_answer", t_without_the_list_a_new_text_hides_every_answer},
            {"a_new_text_is_one_difference_and_every_answer_is_judged", t_a_new_text_is_one_difference_and_every_answer_is_judged},
            {"a_past_that_waited_for_its_answer_may_differ_beside_it", t_a_past_that_waited_for_its_answer_may_differ_beside_it},
            {"a_record_that_answers_nobody_ends_no_wait", t_a_record_that_answers_nobody_ends_no_wait},
            {"an_answer_on_its_way_is_waited_for", t_an_answer_on_its_way_is_waited_for},
            {"a_difference_beside_is_wrong_when_nobody_waits", t_a_difference_beside_is_wrong_when_nobody_waits},
            {"a_wrong_answer_behind_a_new_text_is_found", t_a_wrong_answer_behind_a_new_text_is_found},
            {"a_declaration_before_an_answer_moves_no_judgement", t_a_declaration_before_an_answer_moves_no_judgement},
            {"another_cause_beside_a_new_text_is_found", t_another_cause_beside_a_new_text_is_found},
            {"a_text_that_is_not_taken_hides_nothing", t_a_text_that_is_not_taken_hides_nothing},
            {"a_refused_or_endless_conversation_is_wrong", t_a_refused_or_endless_conversation_is_wrong},
            {"the_same_step_without_an_answer_is_counted_and_not_wrong", t_the_same_step_without_an_answer_is_counted_and_not_wrong},
            {"what_an_import_declared_does_not_count", t_what_an_import_declared_does_not_count},
            {"the_list_does_not_go_with_one_old_version", t_the_list_does_not_go_with_one_old_version},
            {"the_run_stays_within_the_memory_it_asks_for", t_the_run_stays_within_the_memory_it_asks_for},
            {"a_list_that_does_not_hold_is_refused", t_a_list_that_does_not_hold_is_refused},
            {"an_own_input_of_a_listed_kind_is_judged", t_an_own_input_of_a_listed_kind_is_judged},
            {"what_an_answer_sets_off_is_counted_on_both_sides", t_what_an_answer_sets_off_is_counted_on_both_sides},
            {"what_another_message_sets_off_is_judged", t_what_another_message_sets_off_is_judged},
            {"the_judge_is_told_when_records_beside_differ_too", t_the_judge_is_told_when_records_beside_differ_too},
            {"a_cause_that_moved_between_the_listed_kinds_is_found", t_a_cause_that_moved_between_the_listed_kinds_is_found})

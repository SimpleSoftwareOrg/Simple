#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { LATE_FILED = 16, LATE_QUESTION = 256, LATE_SLOW_MS = 600, LATE_FIRST_STORE = 1, LATE_EVERY_MS = 200 };

typedef struct late_filed {
    uint64_t due_ms;
    uint32_t classes_left_out;
    uint32_t round;
    bool taken;
    uint8_t reserved[7];
    char question[LATE_QUESTION];
} late_filed;

typedef struct late_desk {
    pageblocks_asks kit;
    late_filed filed[LATE_FILED];
    uint32_t count;
    uint32_t plans;
    bool restarts;
    bool turns;
    bool takes_right;
    uint8_t reserved[5];
} late_desk;

static late_desk late_all;

static void late_question(const pageblocks_source *source, late_filed *asked) {
    core_buf_t out;
    memset(asked, 0, sizeof *asked);
    if (!core_buf_init(&out, asked->question, sizeof asked->question)) return;
    core_buf_put_str(&out, core_str_from_cstr(source->look->read));
    (void)json_write(&out, source->arguments);
    core_buf_put_str(&out, source->only);
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, source->after);
    asked->classes_left_out = source->classes_left_out;
    asked->round = late_all.restarts ? late_all.plans : 0;
}

static late_filed *late_file(const late_filed *asked) {
    for (uint32_t index = 0; index < late_all.count; index++) {
        late_filed *one = &late_all.filed[index];
        if (one->classes_left_out == asked->classes_left_out && one->round == asked->round && strcmp(one->question, asked->question) == 0) return one;
    }
    if (late_all.count == LATE_FILED) return NULL;
    late_all.filed[late_all.count] = *asked;
    late_all.count++;
    return &late_all.filed[late_all.count - 1];
}

static bool late_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return late_all.kit.ops->now(ctx, ask, moment);
}

static pageblocks_state late_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return late_all.kit.ops->read(ctx, ask, src, ans);
}

static bool late_base_opened(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src) {
    return late_all.kit.ops->opened(ctx, ask, src);
}

static bool late_base_leads(void *ctx, const pageblocks_ask *ask, const pageaddress_row *page) {
    return late_all.kit.ops->leads(ctx, ask, page);
}

static bool late_base_late(void *ctx) {
    return late_all.kit.ops->late(ctx);
}

static pageblocks_state late_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    blocks_kit *kit = context;
    late_filed asked;
    if (strcmp(source->look->read, "library.days") != 0) return late_all.kit.ops->read(context, ask, source, answer);
    late_question(source, &asked);
    asked.due_ms = kit->now_ms + LATE_SLOW_MS;
    late_filed *own = late_file(&asked);
    if (own == NULL) return PAGEBLOCKS_FAILED;
    if (kit->now_ms < own->due_ms) return PAGEBLOCKS_LATER;
    own->taken = true;
    return late_all.kit.ops->read(context, ask, source, answer);
}

static pageblocks_state late_noted(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    blocks_kit *kit = context;
    pageblocks_state state = late_all.kit.ops->read(context, ask, source, answer);
    kit->store++;
    if (late_all.takes_right) kit->person.count = 0;
    return state;
}

static pageblocks_found late_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pageblocks_found found = late_all.kit.ops->plan(context, address, ask, plan);
    late_all.plans++;
    if (late_all.turns && late_all.plans > 1) {
        pageblocks_block first = plan->blocks[0];
        plan->blocks[0] = plan->blocks[1];
        plan->blocks[1] = first;
    }
    return found;
}

static const pageblocks_asks_ops late_base_ops = {.now = late_base_now, .plan = late_plan, .read = late_base_read,
                                                  .opened = late_base_opened, .leads = late_base_leads, .late = late_base_late};
static const pageblocks_asks_ops late_slow_ops = {.now = late_base_now, .plan = late_plan, .read = late_read,
                                                  .opened = late_base_opened, .leads = late_base_leads, .late = late_base_late};
static const pageblocks_asks_ops late_noted_ops = {.now = late_base_now, .plan = late_plan, .read = late_noted,
                                                   .opened = late_base_opened, .leads = late_base_leads, .late = late_base_late};

static blocks_kit *late_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    memset(&late_all, 0, sizeof late_all);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_MONEY);
    late_all.kit = kit->asks;
    kit->asks.ops = &late_slow_ops;
    return kit;
}

static pageblocks_turn late_run(blocks_kit *kit, uint64_t every_ms, uint64_t until_ms) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    while ((turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS) && kit->steps < BLOCKS_STEPS_MAX && kit->now_ms < until_ms) {
        turn = blocks_kit_step(kit);
        if (every_ms > 0) kit->store = LATE_FIRST_STORE + kit->now_ms / every_ms;
    }
    return turn;
}

static bool late_whole(void) {
    return blocks_kit_sound() && blocks_kit_says("Winter Hours") && blocks_kit_says("Fern") && blocks_kit_says("Lantern Book") &&
           !blocks_kit_says("This page changed") && !blocks_kit_says("could not be read");
}

static void late_busy(ctest_t *test, bool restarts, uint64_t least_ms, uint64_t below_ms) {
    blocks_kit *kit = late_page();
    late_all.restarts = restarts;
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, late_run(kit, LATE_EVERY_MS, UINT64_MAX), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, late_all.plans, 3);
    CHECK_EQ_U64(test, late_all.count, restarts ? 3 : 1);
    CHECK(test, late_whole() && kit->now_ms >= least_ms && kit->now_ms < below_ms);
}

static void t_a_store_that_never_rests_gives_the_page(ctest_t *test) {
    late_busy(test, false, LATE_SLOW_MS, LATE_SLOW_MS + LATE_EVERY_MS / 2);
    late_busy(test, true, 2 * LATE_EVERY_MS + LATE_SLOW_MS, 3 * LATE_EVERY_MS + LATE_SLOW_MS);
}

static void t_a_change_at_every_step_gives_the_page(ctest_t *test) {
    blocks_kit *kit = late_page();
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    kit->asks.ops = &late_base_ops;
    CHECK(test, blocks_kit_start(kit));
    while (turn == PAGEBLOCKS_MORE && kit->steps < BLOCKS_STEPS_MAX) {
        turn = blocks_kit_step(kit);
        kit->store++;
    }
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    CHECK(test, late_whole() && late_all.plans == 3 && blocks_kit_clean());
}

static void t_a_right_taken_after_the_last_beginning_ends_the_page(ctest_t *test) {
    blocks_kit *kit = late_page();
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, late_run(kit, LATE_EVERY_MS, 3 * LATE_EVERY_MS), PAGEBLOCKS_WAITS);
    CHECK_EQ_U64(test, late_all.plans, 3);
    kit->person.count = 0;
    CHECK_EQ_U64(test, late_run(kit, 0, UINT64_MAX), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, blocks_kit_count("This page changed while it was being made. Load it again."), 1);
    CHECK(test, blocks_kit_sound() && !blocks_kit_says("Winter Hours") && !blocks_kit_says("Lantern Book") && !blocks_kit_says("fee"));
}

static void t_what_the_look_writes_itself_is_no_change(ctest_t *test) {
    blocks_kit *kit = late_page();
    kit->asks.ops = &late_base_ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    uint32_t steps = kit->steps;
    kit = late_page();
    kit->asks.ops = &late_noted_ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, steps);
    CHECK(test, late_whole() && late_all.plans == 1 && blocks_kit_says("\"fee\":"));
}

static void t_a_right_taken_while_the_look_reads_is_seen(ctest_t *test) {
    blocks_kit *kit = late_page();
    kit->asks.ops = &late_noted_ops;
    late_all.takes_right = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, late_all.plans, 2);
    CHECK(test, blocks_kit_says("Lantern Book") && !blocks_kit_says("\"fee\":") && blocks_kit_says("Winter Hours"));
}

static void t_a_late_answer_goes_to_its_question_and_not_to_its_place(ctest_t *test) {
    blocks_kit *kit = late_page();
    late_all.turns = true;
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, late_run(kit, 0, LATE_EVERY_MS), PAGEBLOCKS_WAITS);
    CHECK_EQ_U64(test, late_all.count, 1);
    kit->store++;
    CHECK_EQ_U64(test, late_run(kit, 0, UINT64_MAX), PAGEBLOCKS_DONE);
    CHECK(test, late_whole() && late_all.count == 1 && late_all.filed[0].taken && kit->now_ms < LATE_SLOW_MS + LATE_EVERY_MS);
    CHECK(test, blocks_kit_says("{\"id\":\"_b1\"") && strstr(blocks_kit_lines(), "\"b2\":{") < strstr(blocks_kit_lines(), "\"b1\":{"));
}

static void t_a_late_answer_for_other_rights_is_left(ctest_t *test) {
    blocks_kit *kit = late_page();
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, late_run(kit, 0, LATE_EVERY_MS), PAGEBLOCKS_WAITS);
    kit->person.count = 1;
    CHECK_EQ_U64(test, late_run(kit, 0, UINT64_MAX), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, late_all.count, 2);
    CHECK(test, !late_all.filed[0].taken && late_all.filed[1].taken && blocks_kit_says("Winter Hours") && !blocks_kit_says("\"fee\":"));
    CHECK(test, late_all.filed[0].classes_left_out != late_all.filed[1].classes_left_out && kit->now_ms >= LATE_EVERY_MS + LATE_SLOW_MS);
}

CTEST_SUITE("pageblocks_late", {"a_store_that_never_rests_gives_the_page", t_a_store_that_never_rests_gives_the_page},
            {"a_change_at_every_step_gives_the_page", t_a_change_at_every_step_gives_the_page},
            {"a_right_taken_after_the_last_beginning_ends_the_page", t_a_right_taken_after_the_last_beginning_ends_the_page},
            {"what_the_look_writes_itself_is_no_change", t_what_the_look_writes_itself_is_no_change},
            {"a_right_taken_while_the_look_reads_is_seen", t_a_right_taken_while_the_look_reads_is_seen},
            {"a_late_answer_goes_to_its_question_and_not_to_its_place", t_a_late_answer_goes_to_its_question_and_not_to_its_place},
            {"a_late_answer_for_other_rights_is_left", t_a_late_answer_for_other_rights_is_left})

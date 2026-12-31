#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { ROOM_THREE_AT_NIGHT = 1766797200, ROOM_FIVE_HOURS = 18000 };

typedef struct room_seen {
    uint64_t plans;
    size_t room;
    size_t scratch;
    bool breaks;
    bool known;
    bool claims;
    uint8_t reserved[5];
} room_seen;

static const pageaddress_row room_new = {.name = "new", .pattern = "/new", .title = "New"};
static room_seen room_all;

static bool room_bind(pageblocks_plan *plan, pageblocks_block *block) {
    const pageblocks_part *known = blocks_kit_part(PART_LOANS);
    pageblocks_part *part = core_arena_alloc(plan->room, sizeof *part, _Alignof(pageblocks_part));
    pageblocks_bound *bound = core_arena_alloc(plan->room, sizeof *bound, _Alignof(pageblocks_bound));
    screenblock_drawn *drawn = core_arena_alloc(plan->room, sizeof *drawn, _Alignof(screenblock_drawn));
    core_str_t text = core_str_from_cstr(known->drawn->document);
    char *own = core_arena_alloc(plan->room, text.len + 1, 1);
    if (part == NULL || bound == NULL || drawn == NULL || own == NULL) return false;
    memcpy(own, text.ptr, text.len + 1);
    *drawn = *known->drawn;
    *part = *known;
    drawn->document = own;
    part->drawn = drawn;
    block->bound = bound;
    size_t mark = core_arena_mark(plan->scratch);
    return pageblocks_bind(bound, part, &blocks_kit_documents, plan->scratch) && core_arena_reset_to(plan->scratch, mark);
}

static pageblocks_found room_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const blocks_kit *kit = context;
    room_all.plans++;
    room_all.room = plan->room->cap - plan->room->used;
    room_all.scratch = plan->scratch->cap - plan->scratch->used;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Kept elsewhere"), .person = core_str_from_cstr("Ash"), .next_answered = true};
    if (room_all.known) plan->address = (pageaddress){.row = &room_new};
    if ((address == NULL && !room_all.known && !room_all.claims) || ask->asking == NULL) return PAGEBLOCKS_NO_PAGE;
    for (uint32_t index = 0; index < kit->block_count; index++) {
        plan->blocks[index] = kit->blocks[index];
        if (!room_bind(plan, &plan->blocks[index]) || room_all.breaks) return PAGEBLOCKS_NO_PAGE;
    }
    plan->block_count = kit->block_count;
    plan->values[0] = kit->value;
    plan->value_count = 1;
    return PAGEBLOCKS_PAGE;
}

static const pageblocks_asks_ops *room_base_ops;

static bool room_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return room_base_ops->now(ctx, ask, moment);
}

static pageblocks_state room_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return room_base_ops->read(ctx, ask, src, ans);
}

static bool room_base_opened(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src) {
    return room_base_ops->opened(ctx, ask, src);
}

static bool room_base_leads(void *ctx, const pageblocks_ask *ask, const pageaddress_row *page) {
    return room_base_ops->leads(ctx, ask, page);
}

static bool room_base_late(void *ctx) {
    return room_base_ops->late(ctx);
}

static const pageblocks_asks_ops room_asks_ops = {
    .now = room_base_now, .plan = room_plan, .read = room_base_read,
    .opened = room_base_opened, .leads = room_base_leads, .late = room_base_late};

static blocks_kit *room_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    memset(&room_all, 0, sizeof room_all);
    blocks_kit_block(kit, PART_LOANS);
    room_base_ops = kit->asks.ops;
    kit->asks.ops = &room_asks_ops;
    return kit;
}

static void t_a_block_that_lives_in_the_look_is_drawn(ctest_t *test) {
    blocks_kit *kit = room_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("\"Lantern Book\"") && blocks_kit_says("Kept elsewhere"));
    CHECK_EQ_U64(test, room_all.plans, 1);
    CHECK_EQ_U64(test, room_all.room, PAGEBLOCKS_ROOM_BYTES);
    CHECK(test, room_all.scratch > PAGEBLOCKS_ROOM_BYTES);
}

static void t_what_a_person_may_not_see_leaves_no_trace(ctest_t *test) {
    blocks_kit *kit = room_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"Lantern Book\"") && !blocks_kit_leaks());
    CHECK(test, !blocks_kit_says("\"fee\":") && !blocks_kit_says("\"secret\":"));
}

static void t_a_store_that_changes_brings_a_new_plan_with_an_empty_room(ctest_t *test) {
    blocks_kit *kit = room_page();
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, room_all.plans, 1);
    kit->store++;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, room_all.plans >= 2 && blocks_kit_sound() && blocks_kit_says("\"Lantern Book\""));
    CHECK_EQ_U64(test, room_all.room, PAGEBLOCKS_ROOM_BYTES);
}

static bool room_draws_new(bool known, bool claims) {
    blocks_kit *kit = room_page();
    kit->ask.address = core_str_from_cstr("/new?try=4");
    room_all.known = known;
    room_all.claims = claims;
    return blocks_kit_run(kit) == PAGEBLOCKS_DONE && blocks_kit_sound() && blocks_kit_says("\"Lantern Book\"");
}

static void t_a_page_that_is_only_tried_has_the_address_the_plan_gives(ctest_t *test) {
    CHECK(test, !room_draws_new(false, false));
    CHECK(test, room_draws_new(true, false));
    CHECK(test, !blocks_kit_says("There is no such page"));
    CHECK(test, !room_draws_new(false, true));
    CHECK(test, blocks_kit_says("There is no such page"));
}

static bool room_says_today(int64_t now, const char *today) {
    blocks_kit *kit = room_page();
    kit->ask.now_utc = now;
    kit->asking.now_s = now;
    return blocks_kit_run(kit) == PAGEBLOCKS_DONE && blocks_kit_says(today);
}

static void t_the_day_of_a_page_turns_in_the_morning_and_not_at_midnight(ctest_t *test) {
    CHECK(test, room_says_today(ROOM_THREE_AT_NIGHT, "\"today\":\"2025-12-26\""));
    CHECK(test, room_says_today(ROOM_THREE_AT_NIGHT + ROOM_FIVE_HOURS, "\"today\":\"2025-12-27\""));
}

CTEST_SUITE("pageblocks_room", {"a_block_that_lives_in_the_look_is_drawn", t_a_block_that_lives_in_the_look_is_drawn},
            {"what_a_person_may_not_see_leaves_no_trace", t_what_a_person_may_not_see_leaves_no_trace},
            {"a_store_that_changes_brings_a_new_plan_with_an_empty_room", t_a_store_that_changes_brings_a_new_plan_with_an_empty_room},
            {"the_day_of_a_page_turns_in_the_morning_and_not_at_midnight", t_the_day_of_a_page_turns_in_the_morning_and_not_at_midnight},
            {"a_page_that_is_only_tried_has_the_address_the_plan_gives", t_a_page_that_is_only_tried_has_the_address_the_plan_gives})

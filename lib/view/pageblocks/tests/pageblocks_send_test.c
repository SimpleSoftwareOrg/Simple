#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { SEND_STAMP = 16, SEND_BYTES = 256, SEND_TITLE = 60, SEND_LETTERS = 1200 };

static char send_holds[SEND_BYTES];

static blocks_kit *send_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    return kit;
}

static core_str_t send_held(const char *surface, const char *stamp, const char *weight) {
    core_buf_t out;
    if (!core_buf_init(&out, send_holds, sizeof send_holds)) return (core_str_t){0};
    core_buf_put_str(&out, core_str_from_cstr(surface));
    core_buf_put_char(&out, '.');
    core_buf_put_str(&out, core_str_from_cstr(stamp));
    core_buf_put_char(&out, '.');
    core_buf_put_str(&out, core_str_from_cstr(weight));
    return core_buf_str(&out);
}

static const char *send_stamp(void) {
    static char stamp[SEND_STAMP + 1];
    core_str_t lines = core_str_from_cstr(blocks_kit_lines());
    core_str_t name = core_str_from_cstr("\"stamp\":\"");
    size_t place = core_str_find(lines, name);
    if (place == CORE_NPOS || lines.len - place < name.len + SEND_STAMP) return "";
    for (size_t index = 0; index < SEND_STAMP; index++) stamp[index] = lines.ptr[place + name.len + index];
    return stamp;
}

static void t_the_first_line_names_the_page(ctest_t *test) {
    blocks_kit *kit = send_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, core_str_starts_with(core_str_from_cstr(blocks_kit_lines()),
                                     core_str_from_cstr("{\"at\":\"/\",\"title\":\"Friday 26 December\",\"how\":\"new\",\"surface\":\"p1\",\"stamp\":\"")));
    CHECK(test, blocks_kit_says("\"weight\":[") && blocks_kit_says("],\"drop\":[]}\n"));
    CHECK_EQ_U64(test, core_str_from_cstr(send_stamp()).len, SEND_STAMP);
}

static core_str_t send_title;
static pageblocks_asks send_asks;

static bool send_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return send_asks.ops->now(ctx, ask, moment);
}

static pageblocks_state send_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return send_asks.ops->read(ctx, ask, src, ans);
}

static bool send_base_opened(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src) {
    return send_asks.ops->opened(ctx, ask, src);
}

static bool send_base_leads(void *ctx, const pageblocks_ask *ask, const pageaddress_row *page) {
    return send_asks.ops->leads(ctx, ask, page);
}

static bool send_base_late(void *ctx) {
    return send_asks.ops->late(ctx);
}

static pageblocks_found send_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pageblocks_found found = send_asks.ops->plan(context, address, ask, plan);
    plan->page.title = send_title;
    return found;
}

static const pageblocks_asks_ops send_asks_ops = {
    .now = send_base_now, .plan = send_plan, .read = send_base_read,
    .opened = send_base_opened, .leads = send_base_leads, .late = send_base_late};

static void send_titled(ctest_t *test, blocks_kit *kit, core_str_t title) {
    send_title = title;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("Lantern Book"));
}

static void t_the_title_of_the_first_line_is_cleaned(ctest_t *test) {
    static char letters[SEND_LETTERS];
    blocks_kit *kit = send_page();
    send_asks = kit->asks;
    kit->asks.ops = &send_asks_ops;
    send_titled(test, kit, core_str_from_cstr("Fri\xff 26"));
    CHECK(test, blocks_kit_says("\"title\":\"Fri? 26\",\"how\""));
    send_titled(test, kit, core_str_from_cstr("Fri\u202eday\n 26"));
    CHECK(test, blocks_kit_says("\"title\":\"Friday 26\",\"how\"") && !blocks_kit_says("\u202e"));
    send_titled(test, kit, (core_str_t){0});
    CHECK(test, blocks_kit_says("\"title\":\"This page\",\"how\""));
    memset(letters, 'n', sizeof letters);
    send_titled(test, kit, (core_str_t){.ptr = letters, .len = 160});
    CHECK(test, blocks_kit_says("nnn\",\"how\"") && !blocks_kit_says("\u2026"));
    send_titled(test, kit, (core_str_t){.ptr = letters, .len = sizeof letters});
    CHECK(test, blocks_kit_says("nnn\u2026\",\"how\"") && blocks_kit_count("nnnnn") <= 2 * 160);
}

static void t_the_same_page_again_only_sends_its_data(ctest_t *test) {
    blocks_kit *kit = send_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    kit->ask.from = core_str_from_cstr("/");
    kit->ask.holds = send_held("p1", send_stamp(), "40.60.2000.900");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"stay\",\"surface\":\"p1\"") && !blocks_kit_says("createSurface"));
    kit->ask.holds = send_held("p1", "0000000000000000", "40.60.2000.900");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"new\",\"surface\":\"p2\"") && blocks_kit_says("\"drop\":[\"p1\"]}"));
}

static void t_every_answer_of_a_page_says_how_far_the_log_was_seen(ctest_t *test) {
    blocks_kit *kit = send_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("\"live\""));
    kit->ask.live = UINT64_MAX;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"new\"") && blocks_kit_says("\",\"live\":\"18446744073709551615\",\"late\":false,\"weight\":["));
    kit->ask.late = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"live\":\"18446744073709551615\",\"late\":true,\"weight\":["));
    kit->ask.from = core_str_from_cstr("/");
    kit->ask.holds = send_held("p1", send_stamp(), "40.60.2000.900");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"stay\"") && blocks_kit_count("\"live\":\"18446744073709551615\"") == 1);
    kit->no_page = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && !blocks_kit_says("\"live\""));
}

static void t_a_page_under_the_shown_one_keeps_it_below(ctest_t *test) {
    char near_full[SEND_BYTES];
    blocks_kit *kit = send_page();
    kit->ask.address = core_str_from_cstr("/night/2025-12-26");
    kit->ask.from = core_str_from_cstr("/");
    kit->ask.holds = send_held("p1", "0000000000000000", "40.60.2000.900");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"over\",\"surface\":\"p2\"") && blocks_kit_says("\"drop\":[]}"));
    (void)snprintf(near_full, sizeof near_full, "40.60.2000.%d", SCREENFRAME_ALL_KEPT - 1);
    kit->ask.holds = send_held("p1", "0000000000000000", near_full);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"new\"") && blocks_kit_says("\"drop\":[\"p1\"]}"));
    kit->ask.holds = send_held("p1", "0000000000000000", "40.60.2000.900");
    kit->ask.from = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"new\"") && blocks_kit_says("\"drop\":[\"p1\"]}"));
}

static void t_the_arrow_from_night_to_night_keeps_the_page_below(ctest_t *test) {
    blocks_kit *kit = send_page();
    kit->ask.address = core_str_from_cstr("/night/2025-12-27");
    kit->ask.from = core_str_from_cstr("/night/2025-12-26");
    kit->ask.holds = core_str_from_cstr("p1.0000000000000000.40.60.2000.900,p2.1111111111111111.40.60.2000.900");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"how\":\"new\",\"surface\":\"p3\"") && blocks_kit_says("\"drop\":[\"p2\"]}"));
    kit->ask.address = core_str_from_cstr("/night/2025-12-26/seal");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("\"drop\":[\"p2\"]}"));
    kit->ask.address = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"drop\":[\"p2\"]}"));
}

static void t_what_the_browser_says_it_holds_is_believed_only_when_whole(ctest_t *test) {
    static const char *const bad[] = {"p1", "p1.0000000000000000", "p1.0000000000000000.1.2", "p1.0000000000000000.1.2.3.4.5", "p1.000.1.2.3.4",
                                      "p1.0000000000000000.1.2.x.4", "p1.0000000000000000.1.2.3.4.", "q1.0000000000000000.1.2.3.4",
                                      "p1.0000000000000000.1.2.3,p2.0000000000000000.1.2.3,p3.0000000000000000.1.2.3", ",p1.0000000000000000.1.2.3"};
    blocks_kit *kit = send_page();
    kit->ask.from = core_str_from_cstr("/");
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        kit->ask.holds = core_str_from_cstr(bad[index]);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK(test, blocks_kit_says("\"how\":\"new\",\"surface\":\"p1\"") && blocks_kit_says("\"drop\":[]}"));
    }
}

static void t_an_unknown_address_and_a_closed_one_say_the_same(ctest_t *test) {
    blocks_kit *kit = send_page();
    kit->no_page = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && !blocks_kit_says("Loans") && blocks_kit_sound());
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls + kit->reads[BLOCKS_DAYS].calls, 0);
    CHECK_EQ_U64(test, kit->steps, 3);
    kit->no_page = false;
    kit->ask.address = core_str_from_cstr("/nowhere");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && !blocks_kit_says("Loans"));
}

static void t_the_next_rows_are_asked_from_the_named_block_only(ctest_t *test) {
    blocks_kit *kit = send_page();
    kit->reads[BLOCKS_LOANS].before = 7;
    kit->ask.address = core_str_from_cstr("/?after=b1.n40");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, core_str_eq(kit->reads[BLOCKS_LOANS].after, core_str_from_cstr("n40")) && kit->reads[BLOCKS_DAYS].after.len == 0);
    CHECK(test, blocks_kit_says("You see 8 to 9 of 9."));
    kit->ask.address = core_str_from_cstr("/?after=b2.n40");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, core_str_eq(kit->reads[BLOCKS_DUTY].after, core_str_from_cstr("n40")) && kit->reads[BLOCKS_LOANS].after.len == 0);
    CHECK(test, !blocks_kit_says("You see 8"));
}

static void t_the_same_question_from_another_place_is_not_the_same(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_WIDE);
    kit->ask.address = core_str_from_cstr("/?after=b2.n40");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 2);
}

static void t_a_page_too_long_is_shortened_and_still_whole(ctest_t *test) {
    blocks_kit *kit = send_page();
    blocks_kit_give(kit, BLOCKS_READERS);
    while (kit->block_count < BLOCKPAGE_BLOCKS) blocks_kit_block(kit, PART_WIDE);
    kit->reads[BLOCKS_LOANS].count = 40;
    kit->reads[BLOCKS_LOANS].title_repeat = SEND_TITLE / 12;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("\"Show "));
    CHECK(test, kit->steps > 2 + 13 + 12);
    CHECK(test, blocks_kit_says("\"b12\"") && blocks_kit_says("Winter Hours"));
}

static void t_more_blocks_than_a_page_has_are_no_page(ctest_t *test) {
    blocks_kit *kit = send_page();
    while (kit->block_count <= BLOCKPAGE_BLOCKS) blocks_kit_block(kit, PART_NEXT);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_BROKEN);
    CHECK_EQ_U64(test, core_buf_len(&kit->lines), 0);
    CHECK(test, blocks_kit_clean());
}

CTEST_SUITE("pageblocks_send", {"the_first_line_names_the_page", t_the_first_line_names_the_page},
            {"the_title_of_the_first_line_is_cleaned", t_the_title_of_the_first_line_is_cleaned},
            {"the_same_page_again_only_sends_its_data", t_the_same_page_again_only_sends_its_data},
            {"every_answer_of_a_page_says_how_far_the_log_was_seen", t_every_answer_of_a_page_says_how_far_the_log_was_seen},
            {"a_page_under_the_shown_one_keeps_it_below", t_a_page_under_the_shown_one_keeps_it_below},
            {"the_arrow_from_night_to_night_keeps_the_page_below", t_the_arrow_from_night_to_night_keeps_the_page_below},
            {"what_the_browser_says_it_holds_is_believed_only_when_whole", t_what_the_browser_says_it_holds_is_believed_only_when_whole},
            {"an_unknown_address_and_a_closed_one_say_the_same", t_an_unknown_address_and_a_closed_one_say_the_same},
            {"the_next_rows_are_asked_from_the_named_block_only", t_the_next_rows_are_asked_from_the_named_block_only},
            {"the_same_question_from_another_place_is_not_the_same", t_the_same_question_from_another_place_is_not_the_same},
            {"a_page_too_long_is_shortened_and_still_whole", t_a_page_too_long_is_shortened_and_still_whole},
            {"more_blocks_than_a_page_has_are_no_page", t_more_blocks_than_a_page_has_are_no_page})

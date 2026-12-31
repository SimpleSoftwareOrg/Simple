#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static const char link_button[] = "{\"id\":\"b1__loan\",\"component\":\"Button\"";
static const char link_words[] = "{\"id\":\"b1__loan\",\"component\":\"Column\",\"children\":[\"b1__loan_t\"]}";

static blocks_kit *link_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_GO);
    kit->reads[BLOCKS_LOANS].leads = "night:2025-12-31";
    kit->reads[BLOCKS_LOANS].count = 40;
    return kit;
}

static bool link_quiet(void) {
    return !blocks_kit_says("/night/") && !blocks_kit_says("night:") && !blocks_kit_says("access") && !blocks_kit_says("\"open\"");
}

static void t_a_link_leads_to_the_page_of_its_thing(ctest_t *test) {
    blocks_kit *kit = link_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, blocks_kit_count("\"open\":\"/night/2025-12-31\""), 40);
    CHECK(test, blocks_kit_says(link_button) && blocks_kit_says("\"to\":{\"@path\":\"open\"}"));
    CHECK_EQ_U64(test, kit->led, 1);
}

static const pageblocks_asks_ops *link_base_ops;

static bool link_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return link_base_ops->now(ctx, ask, moment);
}

static pageblocks_found link_base_plan(void *ctx, const pageaddress *addr, const pageblocks_ask *ask, pageblocks_plan *plan) {
    return link_base_ops->plan(ctx, addr, ask, plan);
}

static pageblocks_state link_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return link_base_ops->read(ctx, ask, src, ans);
}

static void t_a_link_to_a_closed_page_is_its_words(ctest_t *test) {
    static const pageblocks_asks_ops no_leads = {.now = link_base_now, .plan = link_base_plan, .read = link_base_read};
    blocks_kit *kit = link_page();
    kit->closed = "/night/{night}";
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says(link_words) && !blocks_kit_says(link_button) && link_quiet());
    CHECK_EQ_U64(test, blocks_kit_count("\"title\":\"Lantern Book\""), 40);
    CHECK_EQ_U64(test, kit->led, 1);
    kit = link_page();
    link_base_ops = kit->asks.ops;
    kit->asks.ops = &no_leads;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says(link_words) && link_quiet());
}

static void t_a_link_needs_a_page_with_one_value_and_an_open_class(ctest_t *test) {
    static const pageaddress_row pages[] = {
        {.name = "/", .pattern = "/", .title = "Today"},
        {.name = "/night", .pattern = "/night", .title = "Day", .thing = "night"},
    };
    static screenblock_need classes[BLOCKS_CLASS_ROWS];
    blocks_kit *kit = link_page();
    kit->rules.addresses = pages;
    kit->rules.address_count = 2;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says(link_words) && link_quiet());
    kit = link_page();
    memcpy(classes, kit->rules.classes, sizeof classes);
    classes[ROWS_CLASS_OPEN - 1] = classes[ROWS_CLASS_MONEY - 1];
    kit->rules.classes = classes;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says(link_words) && !blocks_kit_says(link_button));
}

static void t_a_page_that_closes_between_two_steps_is_no_link(ctest_t *test) {
    for (uint32_t steps = 1; steps < BLOCKS_STEPS_MAX; steps++) {
        blocks_kit *kit = link_page();
        pageblocks_turn turn = PAGEBLOCKS_MORE;
        CHECK(test, blocks_kit_start(kit));
        for (uint32_t step = 0; step < steps && turn == PAGEBLOCKS_MORE; step++) turn = blocks_kit_step(kit);
        if (turn != PAGEBLOCKS_MORE) return;
        kit->closed = "/night/{night}";
        kit->store++;
        while (turn == PAGEBLOCKS_MORE) turn = blocks_kit_step(kit);
        CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
        CHECK(test, blocks_kit_says(link_words) && link_quiet());
    }
}

static bool link_open_all(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    const char *closed = context;
    (void)ask;
    return closed == NULL || strcmp(page->name, closed) != 0;
}

static pageblocks *link_look(void *closed) {
    static const pageaddress_row pages[] = {
        {.name = "home", .pattern = "/", .title = "Today", .thing = ""},
        {.name = "shelf", .pattern = "/shelf", .title = "Shelf", .thing = ""},
        {.name = "book", .pattern = "/shelf/{line}", .parent = "shelf", .title = "Book", .thing = "book"},
    };
    static pageblocks_rules rules;
    static pageblocks look;
    memset(&look, 0, sizeof look);
    rules = (pageblocks_rules){.addresses = pages, .address_count = 3};
    static const pageblocks_asks_ops link_open_ops = {.leads = link_open_all};
    look.own.asks = (pageblocks_asks){.context = closed, .ops = &link_open_ops, .rules = &rules};
    return &look;
}

static void t_a_link_may_lead_to_a_page_that_takes_no_value(ctest_t *test) {
    static const struct {
        const char *link;
        const char *address;
    } links[] = {{"page_shelf:all", "/shelf"}, {"page_home:all", "/"},  {"book:7", "/shelf/7"}, {"page_shelf:7", ""},
                 {"page_book:all", ""},        {"page_book:7", ""},     {"page_moon:all", ""},  {"shelf:all", ""},
                 {"page_:all", ""},            {"page_shelf", ""}};
    for (size_t index = 0; index < sizeof links / sizeof links[0]; index++) {
        core_str_t led = pageblocks_link_led(link_look(NULL), core_str_from_cstr(links[index].link));
        CHECK_EQ_U64(test, led.len, strlen(links[index].address));
        CHECK(test, core_str_eq(led, core_str_from_cstr(links[index].address)));
    }
}

static void t_a_link_to_a_whole_page_asks_the_right_to_it(ctest_t *test) {
    static char closed[] = "shelf";
    static const rows_field column = {.name = "to", .kind = ROWS_COLUMN_LINK, .class = ROWS_CLASS_OPEN, .thing = "page_shelf"};
    pageblocks *look = link_look(NULL);
    CHECK(test, pageblocks_link_open(look, &column));
    look = link_look(closed);
    CHECK(test, !pageblocks_link_open(look, &column));
    CHECK_EQ_U64(test, pageblocks_link_led(look, core_str_from_cstr("page_shelf:all")).len, 0);
}

static void t_a_link_that_leads_nowhere_is_the_mark(ctest_t *test) {
    static const char *const links[] = {"seal:2025-12-31", "today:1", "moon:1", "night:2025-02-30", "night:", "/night/2025-12-31"};
    for (size_t index = 0; index < sizeof links / sizeof links[0]; index++) {
        blocks_kit *kit = link_page();
        kit->closed = "/night/{night}/seal";
        kit->reads[BLOCKS_LOANS].leads = links[index];
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, blocks_kit_count("\"open\":\"(not readable)\""), 40);
        CHECK(test, !blocks_kit_says(links[index]) && !blocks_kit_says("\"/night/"));
    }
}

static void t_a_page_that_is_not_there_leads_to_the_first_one(ctest_t *test) {
    blocks_kit *kit = link_page();
    kit->ask.address = core_str_from_cstr("/nowhere");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && blocks_kit_says("\"_back./\"") && blocks_kit_says("\"Back to Today\""));
    kit->ask.address = core_str_from_cstr("/night/2025-02-30");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && blocks_kit_says("\"_back./\""));
    kit->ask.address = core_str_from_cstr("/");
    kit->no_page = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There is no such page for you.") && !blocks_kit_says("\"_back"));
}

CTEST_SUITE("pageblocks_link", {"a_link_leads_to_the_page_of_its_thing", t_a_link_leads_to_the_page_of_its_thing},
            {"a_link_to_a_closed_page_is_its_words", t_a_link_to_a_closed_page_is_its_words},
            {"a_link_needs_a_page_with_one_value_and_an_open_class", t_a_link_needs_a_page_with_one_value_and_an_open_class},
            {"a_page_that_closes_between_two_steps_is_no_link", t_a_page_that_closes_between_two_steps_is_no_link},
            {"a_link_may_lead_to_a_page_that_takes_no_value", t_a_link_may_lead_to_a_page_that_takes_no_value},
            {"a_link_to_a_whole_page_asks_the_right_to_it", t_a_link_to_a_whole_page_asks_the_right_to_it},
            {"a_link_that_leads_nowhere_is_the_mark", t_a_link_that_leads_nowhere_is_the_mark},
            {"a_page_that_is_not_there_leads_to_the_first_one", t_a_page_that_is_not_there_leads_to_the_first_one})

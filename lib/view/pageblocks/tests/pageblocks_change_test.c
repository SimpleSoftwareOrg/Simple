#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { CHANGE_LENT = 65536, CHANGE_ENTRIES = 30, CHANGE_NOTES = 14, CHANGE_STEPS = 60, CHANGE_NAME = 8, CHANGE_LONG = 700 };

typedef struct change_lent {
    char bytes[CHANGE_LENT];
    size_t used;
    blockpage_entry entries[CHANGE_ENTRIES];
    blockpage_note notes[CHANGE_NOTES];
    pageblocks_words words[SCREENBLOCK_SOURCES];
    blockpage_link links[PAGEBLOCKS_LINKS];
    bool gone;
    uint8_t reserved[7];
} change_lent;

static change_lent lent;
static pageblocks_asks change_kit_asks;

static bool change_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return change_kit_asks.ops->now(ctx, ask, moment);
}

static pageblocks_found change_base_plan(void *ctx, const pageaddress *addr, const pageblocks_ask *ask, pageblocks_plan *plan) {
    return change_kit_asks.ops->plan(ctx, addr, ask, plan);
}

static pageblocks_state change_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return change_kit_asks.ops->read(ctx, ask, src, ans);
}

static bool change_base_opened(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src) {
    return change_kit_asks.ops->opened(ctx, ask, src);
}

static bool change_base_leads(void *ctx, const pageblocks_ask *ask, const pageaddress_row *page) {
    return change_kit_asks.ops->leads(ctx, ask, page);
}

static bool change_base_late(void *ctx) {
    return change_kit_asks.ops->late(ctx);
}

static core_str_t change_lend(core_str_t text) {
    core_str_t own = {.ptr = lent.bytes + lent.used, .len = text.len};
    if (lent.used + text.len + 1 > sizeof lent.bytes) return (core_str_t){0};
    if (text.len > 0) memcpy(lent.bytes + lent.used, text.ptr, text.len);
    lent.bytes[lent.used + text.len] = '\0';
    lent.used += text.len + 1;
    return own;
}

static core_str_t change_lend_words(const char *words) {
    return change_lend(core_str_from_cstr(words));
}

static void change_lend_block(pageblocks_block *block) {
    block->key = change_lend(block->key);
    block->title = change_lend(block->title);
    block->foot = change_lend(block->foot);
    block->line = change_lend(block->line);
    block->open = change_lend(block->open);
    for (uint32_t index = 0; index < block->value_count; index++) {
        block->values[index] = (pageblocks_value){.name = change_lend(block->values[index].name), .value = change_lend(block->values[index].value)};
    }
}

static void change_lend_page(blockpage_page *page) {
    page->title = change_lend(page->title);
    page->person = change_lend(page->person);
    page->owners = change_lend(page->owners);
    page->as_of = change_lend_words("23:40");
    page->back = (blockpage_way){.address = change_lend_words("/"), .says = change_lend_words("Today")};
    lent.entries[0] = (blockpage_entry){.address = change_lend_words("/"), .title = change_lend_words("Today"), .icon = change_lend_words("home")};
    lent.entries[1] = (blockpage_entry){.address = change_lend_words("/loans"), .title = change_lend_words("All loans")};
    lent.notes[0] = (blockpage_note){.name = change_lend_words("hello"), .words = change_lend_words("Welcome back")};
    lent.notes[0].buttons[0] = (blockpage_button){.words = change_lend_words("Fine"), .action = change_lend_words("library.fine")};
    page->entries = lent.entries;
    page->notes = lent.notes;
    page->entry_count = 2;
    page->note_count = 1;
}

static pageblocks_found change_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    pageblocks_found found = change_kit_asks.ops->plan(context, address, ask, plan);
    memset(&lent, 0, sizeof lent);
    change_lend_page(&plan->page);
    plan->thing = change_lend(plan->thing);
    plan->values[0] = (pageblocks_value){.name = change_lend(plan->values[0].name), .value = change_lend(plan->values[0].value)};
    for (uint32_t index = 0; index < plan->block_count; index++) change_lend_block(&plan->blocks[index]);
    lent.links[0] = (blockpage_link){.name = change_lend_words("keys"), .address = change_lend_words("https://keys.example.org/")};
    plan->page.links = lent.links;
    plan->page.link_count = 1;
    lent.words[0] = (pageblocks_words){.name = change_lend_words("My loans").ptr, .area = change_lend_words("my shelf").ptr,
                                       .calm = change_lend_words("None of mine.").ptr, .one = change_lend_words("of mine").ptr,
                                       .many = change_lend_words("of ours").ptr};
    if (plan->block_count > 0) plan->blocks[0].words = lent.words;
    return found;
}

static void change_scribble(void) {
    if (!lent.gone) return;
    memset(lent.bytes, 'Z', sizeof lent.bytes);
    memset(lent.entries, 0, sizeof lent.entries);
    memset(lent.notes, 0, sizeof lent.notes);
    memset(lent.words, 0, sizeof lent.words);
    memset(lent.links, 0, sizeof lent.links);
}

static blocks_kit *change_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_NIGHT);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_LOANS].rest = 3;
    kit->thing = core_str_from_cstr("1");
    return kit;
}

static pageblocks_turn change_rest(blocks_kit *kit) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    while (turn == PAGEBLOCKS_MORE && kit->steps < BLOCKS_STEPS_MAX) turn = blocks_kit_step(kit);
    return turn;
}

static bool change_steps(ctest_t *test, blocks_kit *kit, uint32_t count) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    CHECK(test, blocks_kit_start(kit));
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < count; step++) turn = blocks_kit_step(kit);
    return turn == PAGEBLOCKS_MORE;
}

static void t_the_texts_of_a_plan_may_go_after_the_step_that_took_them(ctest_t *test) {
    static char first[PAGEBLOCKS_LINES_BYTES];
    blocks_kit *kit = change_page();
    kit->blocks[1].foot = core_str_from_cstr("Two more are drafts");
    blocks_kit_block(kit, PART_SET);
    blocks_kit_block(kit, PART_LINKS);
    kit->blocks[3].values[0] = (pageblocks_value){.name = core_str_from_cstr("many"), .value = core_str_from_cstr("8")};
    kit->blocks[3].value_count = 1;
    static const pageblocks_asks_ops ops = {.now = change_base_now, .plan = change_plan, .read = change_base_read,
                                            .opened = change_base_opened, .leads = change_base_leads, .late = change_base_late};
    change_kit_asks = kit->asks;
    kit->asks.ops = &ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("All loans") && blocks_kit_says("Welcome back") && blocks_kit_says("Two more are drafts"));
    CHECK(test, blocks_kit_says("Show ") && blocks_kit_says("https://keys.example.org/"));
    memcpy(first, blocks_kit_lines(), sizeof first);
    CHECK(test, blocks_kit_start(kit));
    pageblocks_turn turn = blocks_kit_step(kit);
    lent.gone = true;
    while (turn == PAGEBLOCKS_MORE) {
        change_scribble();
        turn = blocks_kit_step(kit);
    }
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, blocks_kit_lines(), first);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].asked, "{\"brand\":8,\"night\":\"2025-12-26\"}");
}

static void t_the_address_and_what_is_held_may_go_after_the_beginning(ctest_t *test) {
    static char texts[3][64] = {"/night/2025-12-26?after=b1.7", "/", "p1.0000000000000000.40.60.2000.900"};
    blocks_kit *kit = change_page();
    kit->ask.address = core_str_from_cstr(texts[0]);
    kit->ask.from = core_str_from_cstr(texts[1]);
    kit->ask.holds = core_str_from_cstr(texts[2]);
    CHECK(test, blocks_kit_start(kit));
    memset(texts, 'Z', sizeof texts);
    CHECK_EQ_U64(test, change_rest(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"at\":\"/night/2025-12-26?after=b1.7\"") && blocks_kit_says("\"how\":\"over\",\"surface\":\"p2\""));
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].asked, "{\"brand\":2,\"night\":\"2025-12-26\"}");
}

static void t_who_loses_a_right_between_two_steps_gets_nothing_more(ctest_t *test) {
    for (uint32_t last = 1; last < CHANGE_STEPS; last++) {
        blocks_kit *kit = change_page();
        kit->reads[BLOCKS_DUTY].title = blocks_kit_mark;
        if (!change_steps(test, kit, last)) {
            CHECK(test, last > 5 && blocks_kit_leaks());
            return;
        }
        uint32_t calls = kit->reads[BLOCKS_DUTY].calls;
        kit->person.count = 0;
        CHECK_EQ_U64(test, change_rest(kit), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, calls);
        CHECK(test, !blocks_kit_leaks() && blocks_kit_says("You do not have access to the duty list."));
        CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_clean());
    }
    CHECK(test, false);
}

static void t_a_right_that_ends_between_two_steps_is_no_right_any_more(ctest_t *test) {
    for (uint32_t last = 1; last < CHANGE_STEPS; last++) {
        blocks_kit *kit = change_page();
        kit->reads[BLOCKS_DUTY].title = blocks_kit_mark;
        kit->person.rights[0].until_s = kit->asking.now_s + 1;
        if (!change_steps(test, kit, last)) {
            CHECK(test, last > 5 && blocks_kit_leaks());
            return;
        }
        kit->asking.now_s++;
        CHECK_EQ_U64(test, change_rest(kit), PAGEBLOCKS_DONE);
        CHECK(test, !blocks_kit_leaks() && blocks_kit_says("You do not have access to the duty list."));
    }
    CHECK(test, false);
}

static void t_who_is_gone_between_two_steps_gets_no_page(ctest_t *test) {
    for (uint32_t last = 0; last < CHANGE_STEPS; last++) {
        blocks_kit *kit = change_page();
        if (!change_steps(test, kit, last)) return;
        kit->nobody = true;
        CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_BROKEN);
        CHECK_EQ_U64(test, core_buf_len(&kit->lines), 0);
        CHECK(test, blocks_kit_clean());
    }
    CHECK(test, false);
}

static void t_a_row_that_is_gone_is_not_asked_for_and_not_shown(ctest_t *test) {
    for (uint32_t last = 1; last < CHANGE_STEPS; last++) {
        blocks_kit *kit = change_page();
        if (!change_steps(test, kit, last)) {
            CHECK(test, last > 5 && blocks_kit_says("Winter Hours"));
            return;
        }
        uint32_t calls = kit->reads[BLOCKS_DUTY].calls;
        kit->reads[BLOCKS_DAYS].count = 0;
        kit->store++;
        CHECK_EQ_U64(test, change_rest(kit), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, calls);
        CHECK(test, !blocks_kit_says("Winter Hours") && !blocks_kit_says("Fern") && blocks_kit_says("Lantern Book"));
    }
    CHECK(test, false);
}

static void change_until(ctest_t *test, blocks_kit *kit, uint32_t changes, bool rights) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    CHECK(test, blocks_kit_start(kit));
    for (uint32_t change = 0; change < changes; change++) {
        CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
        CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
        kit->store++;
        if (rights) kit->person.count ^= 1;
    }
    turn = change_rest(kit);
    CHECK_EQ_U64(test, turn, PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_clean());
}

static void t_a_page_begins_anew_twice_and_then_ends_when_a_right_changes(ctest_t *test) {
    blocks_kit *kit = change_page();
    change_until(test, kit, 2, true);
    CHECK(test, blocks_kit_says("Lantern Book") && !blocks_kit_says("This page changed"));
    kit = change_page();
    change_until(test, kit, 3, false);
    CHECK(test, blocks_kit_says("Lantern Book") && !blocks_kit_says("This page changed"));
    kit = change_page();
    change_until(test, kit, 3, true);
    CHECK_EQ_U64(test, kit->steps, 7);
    CHECK_EQ_U64(test, blocks_kit_count("This page changed while it was being made. Load it again."), 1);
    CHECK(test, !blocks_kit_says("Lantern Book") && !blocks_kit_says("Loans") && blocks_kit_says("Friday 26 December"));
}

static void t_a_recorded_look_is_written_down_once_when_the_page_begins_anew(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_CASE);
    blocks_kit_give(kit, BLOCKS_READERS);
    kit->thing = core_str_from_cstr("1");
    CHECK(test, change_steps(test, kit, 2));
    CHECK_EQ_U64(test, kit->opened, 1);
    kit->store++;
    CHECK_EQ_U64(test, change_rest(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->opened, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 2);
    CHECK(test, blocks_kit_says("Case Book"));
}

static bool change_opened(void *context, const pageblocks_ask *ask, const pageblocks_source *source) {
    blocks_kit *kit = context;
    bool opened = change_kit_asks.ops->opened(context, ask, source);
    kit->store++;
    return opened;
}

static void t_writing_a_look_down_is_no_change_of_the_page(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_CASE);
    blocks_kit_give(kit, BLOCKS_READERS);
    kit->thing = core_str_from_cstr("1");
    static const pageblocks_asks_ops ops = {.now = change_base_now, .plan = change_base_plan, .read = change_base_read,
                                            .opened = change_opened, .leads = change_base_leads, .late = change_base_late};
    change_kit_asks = kit->asks;
    kit->asks.ops = &ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 4);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 1);
}

static core_str_t change_long(void) {
    static char text[CHANGE_LONG];
    memset(text, 'w', sizeof text);
    return (core_str_t){.ptr = text, .len = sizeof text};
}

static void change_fill_blocks(pageblocks_plan *plan) {
    static char own_text[CHANGE_LONG + 1];
    static const pageblocks_words words[SCREENBLOCK_SOURCES] = {{own_text, own_text, own_text, own_text, own_text, NULL},
                                                                 {own_text, own_text, own_text, own_text, own_text, NULL},
                                                                 {own_text, own_text, own_text, own_text, own_text, NULL},
                                                                 {own_text, own_text, own_text, own_text, own_text, NULL}};
    memset(own_text, 'v', CHANGE_LONG);
    for (uint32_t index = 0; index < plan->block_count; index++) {
        pageblocks_block *block = &plan->blocks[index];
        block->words = words;
        block->title = change_long();
        block->foot = change_long();
        block->line = change_long();
        block->open = change_long();
        block->value_count = PAGEBLOCKS_SETTINGS;
        for (uint32_t place = 0; place < PAGEBLOCKS_SETTINGS; place++) block->values[place] = (pageblocks_value){change_long(), change_long()};
    }
}

static pageblocks_found change_full_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    static char names[CHANGE_NOTES][CHANGE_NAME];
    pageblocks_found found = change_kit_asks.ops->plan(context, address, ask, plan);
    core_str_t text = change_long();
    for (uint32_t index = 0; index < CHANGE_ENTRIES; index++) lent.entries[index] = (blockpage_entry){.address = {"/loans", 6}, .title = text};
    for (uint32_t index = 0; index < CHANGE_NOTES; index++) {
        names[index][0] = 'n';
        names[index][1] = (char)('a' + (int)index);
        lent.notes[index] = (blockpage_note){.name = {names[index], 2}, .words = text, .buttons = {{text, text}, {text, text}}};
    }
    plan->page.entries = lent.entries;
    plan->page.notes = lent.notes;
    plan->page.entry_count = CHANGE_ENTRIES;
    plan->page.note_count = CHANGE_NOTES;
    plan->page.title = text;
    plan->page.as_of = text;
    plan->page.empty = text;
    plan->page.owners = text;
    plan->page.back = (blockpage_way){.address = text, .says = text};
    for (uint32_t index = 0; index < PAGEBLOCKS_LINKS; index++) lent.links[index] = (blockpage_link){text, text};
    plan->page.links = lent.links;
    plan->page.link_count = PAGEBLOCKS_LINKS;
    change_fill_blocks(plan);
    return found;
}

static void t_the_longest_plan_has_room_and_what_is_left_out_is_named(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    while (kit->block_count < BLOCKPAGE_BLOCKS) blocks_kit_block(kit, PART_TEAM);
    kit->ask.wide = 390;
    static const pageblocks_asks_ops ops = {.now = change_base_now, .plan = change_full_plan, .read = change_base_read,
                                            .opened = change_base_opened, .leads = change_base_leads, .late = change_base_late};
    change_kit_asks = kit->asks;
    kit->asks.ops = &ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("Left out: entries of the menu, notes"));
    CHECK(test, blocks_kit_count("wwwww\\u2026") + blocks_kit_count("wwwww\u2026") > 0);
}

CTEST_SUITE("pageblocks_change",
            {"the_texts_of_a_plan_may_go_after_the_step_that_took_them", t_the_texts_of_a_plan_may_go_after_the_step_that_took_them},
            {"the_address_and_what_is_held_may_go_after_the_beginning", t_the_address_and_what_is_held_may_go_after_the_beginning},
            {"who_loses_a_right_between_two_steps_gets_nothing_more", t_who_loses_a_right_between_two_steps_gets_nothing_more},
            {"a_right_that_ends_between_two_steps_is_no_right_any_more", t_a_right_that_ends_between_two_steps_is_no_right_any_more},
            {"who_is_gone_between_two_steps_gets_no_page", t_who_is_gone_between_two_steps_gets_no_page},
            {"a_row_that_is_gone_is_not_asked_for_and_not_shown", t_a_row_that_is_gone_is_not_asked_for_and_not_shown},
            {"a_page_begins_anew_twice_and_then_ends_when_a_right_changes", t_a_page_begins_anew_twice_and_then_ends_when_a_right_changes},
            {"a_recorded_look_is_written_down_once_when_the_page_begins_anew", t_a_recorded_look_is_written_down_once_when_the_page_begins_anew},
            {"writing_a_look_down_is_no_change_of_the_page", t_writing_a_look_down_is_no_change_of_the_page},
            {"the_longest_plan_has_room_and_what_is_left_out_is_named", t_the_longest_plan_has_room_and_what_is_left_out_is_named})

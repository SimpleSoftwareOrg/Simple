#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { STANDARD_LINE = 256, STANDARD_READS = 12 };

static const char *const standard_blocks[] = {
    "tonight 1 basic self_titled card",
    "night_plan 2 basic self_titled",
    "my_shifts 3 basic beside",
    "coming 4 basic card",
    "links 5 basic card",
    "next_nights 6 basic card",
    "earlier_nights 7 basic card",
    "month 8 basic self_titled broad",
    "next_shift 9 basic quiet card aside",
    "waits 10 own self_titled quiet",
    "categories 21 basic card aside",
    "products 22 basic self_titled card",
    "product 23 basic self_titled",
    "till_changes 24 owner quiet card",
    "articles 25 own card",
    "must_read 26 own self_titled quiet",
    "article 27 own self_titled",
    "night_money 41 owner quiet card",
    "night_bar 42 owner self_titled beside",
    "night_door 43 owner card",
    "night_costs 44 owner card beside",
    "night_left 45 owner self_titled",
    "night_tips 46 owner card beside",
    "month_below 47 owner self_titled quiet beside",
    "month_left 48 owner self_titled",
    "month_lines 49 owner self_titled quiet",
    "month_nights 50 owner self_titled quiet beside",
    "posts_waiting 81 owner card",
    "posts_planned 82 owner quiet card",
    "post 83 owner self_titled",
    "posts_not_sent 84 owner quiet card",
    "post_approval 85 owner self_titled quiet card",
    "keys_fine 86 owner self_titled quiet",
    "keys_now 87 owner self_titled quiet",
    "keys_wrong 88 owner self_titled quiet"};

static const char *const standard_pages[] = {
    "tonight basic: tonight keys_now waits next_shift",
    "nights basic: month earlier_nights",
    "night basic: night_plan night_money",
    "money_night owner: night_left night_money night_costs night_tips night_bar night_door",
    "sold_night owner: night_bar night_door",
    "shifts basic: my_shifts",
    "menu basic: links",
    "bar basic: till_changes categories",
    "group basic: products",
    "product basic: product",
    "knowhow own: must_read articles",
    "article own: article",
    "posts owner: keys_wrong posts_waiting posts_not_sent posts_planned keys_fine",
    "post owner: post post_approval",
    "money owner: month_left month_nights month_lines month_below",
    "money_month owner: month_left month_nights month_lines month_below"};

static char standard_line[STANDARD_LINE];
static core_buf_t standard_out;
static screenfile_desk standard_desk;
static core_arena_t standard_room;
static core_arena_t standard_scratch;

static bool standard_begin(const char *line, core_str_t *name) {
    memset(standard_line, 0, sizeof standard_line);
    clubd_screens_desk(&standard_desk, &standard_room, &standard_scratch);
    return core_buf_init(&standard_out, standard_line, sizeof standard_line - 1) &&
           core_str_split_once(core_str_from_cstr(line), core_str_from_cstr(" "), name, NULL);
}

static void standard_word(bool put, const char *word) {
    if (!put) return;
    if (core_buf_len(&standard_out) > 0) core_buf_put_char(&standard_out, ' ');
    core_buf_put_str(&standard_out, core_str_from_cstr(word));
}

static void standard_need(const screenblock_need *need) {
    static const char *const words[] = {[SCREENBLOCK_BASIC] = "basic", [SCREENBLOCK_OWN] = "own", [SCREENBLOCK_OWNER] = "owner"};
    standard_word(true, need->kind <= SCREENBLOCK_OWNER ? words[need->kind] : "area");
}

static const screenfile_block *standard_block(core_str_t name) {
    core_str_t text = {0};
    if (!clubd_screens_standard(SCREENBOOK_BLOCK, name, &text)) return NULL;
    const uint32_t number = clubd_screens_standard_number(SCREENBOOK_BLOCK, name);
    return screenfile_block_read(&standard_desk, &(screenfile_ask){.name = name, .text = text, .number = number});
}

static const screenfile_page *standard_page(core_str_t name) {
    core_str_t text = {0};
    if (!clubd_screens_standard(SCREENBOOK_PAGE, name, &text)) return NULL;
    return screenfile_page_read(&standard_desk, &(screenfile_ask){.name = name, .text = text});
}

static const char *standard_block_line(const char *line) {
    core_str_t name = {0};
    const screenfile_block *block = standard_begin(line, &name) ? standard_block(name) : NULL;
    if (block == NULL) return "no block";
    standard_word(true, block->row.name);
    core_buf_put_char(&standard_out, ' ');
    core_buf_put_u64(&standard_out, block->row.number);
    standard_need(&block->row.need);
    standard_word(block->row.self_titled, "self_titled");
    standard_word(block->row.quiet, "quiet");
    standard_word(block->row.card, "card");
    standard_word(block->row.beside, "beside");
    standard_word(block->row.aside, "aside");
    standard_word(block->row.broad, "broad");
    return standard_line;
}

static uint32_t standard_count(uint8_t kind) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t count = 0;
    while (clubd_screens_standard_at(kind, count, &name, &text)) count++;
    return count;
}

static void t_every_block_keeps_its_number_its_need_and_its_place(ctest_t *test) {
    const size_t count = sizeof standard_blocks / sizeof standard_blocks[0];
    CHECK_EQ_U64(test, standard_count(SCREENBOOK_BLOCK), count);
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, standard_block_line(standard_blocks[index]), standard_blocks[index]);
}

static uint32_t standard_reads(const screenfile_page *page) {
    uint32_t reads = 0;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        const screenfile_block *block = standard_block(core_str_from_cstr(page->entries[index].block));
        reads += block == NULL ? STANDARD_READS : block->drawn.source_count;
    }
    return reads;
}

static void t_every_page_keeps_its_need_and_its_blocks_in_order(ctest_t *test) {
    const size_t count = sizeof standard_pages / sizeof standard_pages[0];
    CHECK_EQ_U64(test, standard_count(SCREENBOOK_PAGE), count);
    for (size_t index = 0; index < count; index++) {
        core_str_t name = {0};
        const screenfile_page *page = standard_begin(standard_pages[index], &name) ? standard_page(name) : NULL;
        CHECK(test, page != NULL);
        if (page == NULL) return;
        standard_word(true, page->address.name);
        standard_need(&page->need);
        core_buf_put_char(&standard_out, ':');
        for (uint32_t place = 0; place < page->entry_count; place++) standard_word(true, page->entries[place].block);
        CHECK_EQ_STR(test, standard_line, standard_pages[index]);
        CHECK(test, standard_reads(page) <= STANDARD_READS);
    }
}

static bool standard_titles_a_page(const char *title) {
    for (size_t index = 0; index < sizeof standard_pages / sizeof standard_pages[0]; index++) {
        core_str_t name = {0};
        const screenfile_page *page = standard_begin(standard_pages[index], &name) ? standard_page(name) : NULL;
        if (page != NULL && strcmp(page->address.title, title) == 0) return true;
    }
    return false;
}

static void t_no_title_drawn_over_a_block_is_the_title_of_a_page(ctest_t *test) {
    for (size_t index = 0; index < sizeof standard_blocks / sizeof standard_blocks[0]; index++) {
        static char title[STANDARD_LINE];
        core_str_t name = {0};
        const screenfile_block *block = standard_begin(standard_blocks[index], &name) ? standard_block(name) : NULL;
        CHECK(test, block != NULL && strlen(block->row.title) < sizeof title);
        if (block == NULL || strlen(block->row.title) >= sizeof title) return;
        if (block->row.self_titled) continue;
        memcpy(title, block->row.title, strlen(block->row.title) + 1);
        CHECK_EQ_STR(test, standard_titles_a_page(title) ? standard_blocks[index] : "", "");
    }
}

CTEST_SUITE("clubd_standard", {"every_block_keeps_its_number_its_need_and_its_place", t_every_block_keeps_its_number_its_need_and_its_place},
            {"every_page_keeps_its_need_and_its_blocks_in_order", t_every_page_keeps_its_need_and_its_blocks_in_order},
            {"no_title_drawn_over_a_block_is_the_title_of_a_page", t_no_title_drawn_over_a_block_is_the_title_of_a_page}, )

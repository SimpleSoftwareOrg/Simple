#include <stdbool.h>
#include <string.h>

#include "apps/club/face/screens_blocks.h"
#include "ctest/ctest.h"
#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/screenmerge/screenmerge.h"
#include "lib/view/screensheet/screensheet.h"

enum { SBT_SHEET_BYTES = 1024, SBT_PAGE_BLOCKS = 12, SBT_PAGE_READS = 12 };

static screensheet g_sbt_sheet;
static char g_sbt_kept[SBT_SHEET_BYTES];
static char g_sbt_text[SBT_SHEET_BYTES + 1];
static screenmerge_room g_sbt_room;
static screenmerge_page g_sbt_page;

typedef struct sbt_block {
    const char *name;
    uint16_t number;
    uint8_t need;
    bool self_titled;
    bool quiet;
    uint8_t reserved;
    uint16_t since;
} sbt_block;

static const sbt_block sbt_blocks[] = {
    {.name = "tonight", .number = 1, .need = SCREENBLOCK_BASIC, .since = 1, .self_titled = true},
    {.name = "night_plan", .number = 2, .need = SCREENBLOCK_BASIC, .since = 2},
    {.name = "my_shifts", .number = 3, .need = SCREENBLOCK_BASIC, .since = 3},
    {.name = "coming", .number = 4, .need = SCREENBLOCK_BASIC, .since = 4},
    {.name = "links", .number = 5, .need = SCREENBLOCK_BASIC, .since = 5},
    {.name = "categories", .number = 21, .need = SCREENBLOCK_BASIC, .since = 6},
    {.name = "products", .number = 22, .need = SCREENBLOCK_BASIC, .since = 7, .self_titled = true},
    {.name = "product", .number = 23, .need = SCREENBLOCK_BASIC, .since = 8, .self_titled = true},
    {.name = "till_changes", .number = 24, .need = SCREENBLOCK_OWNER, .since = 9, .quiet = true},
    {.name = "articles", .number = 25, .need = SCREENBLOCK_OWN, .since = 10},
    {.name = "must_read", .number = 26, .need = SCREENBLOCK_OWN, .since = 11, .quiet = true},
    {.name = "article", .number = 27, .need = SCREENBLOCK_OWN, .since = 12, .self_titled = true},
    {.name = "night_money", .number = 41, .need = SCREENBLOCK_OWNER, .since = 17},
    {.name = "night_bar", .number = 42, .need = SCREENBLOCK_OWNER, .since = 18},
    {.name = "night_door", .number = 43, .need = SCREENBLOCK_OWNER, .since = 19},
    {.name = "posts_waiting", .number = 81, .need = SCREENBLOCK_OWNER, .since = 13},
    {.name = "posts_planned", .number = 82, .need = SCREENBLOCK_OWNER, .since = 14},
    {.name = "post", .number = 83, .need = SCREENBLOCK_OWNER, .since = 15, .self_titled = true},
    {.name = "posts_not_sent", .number = 84, .need = SCREENBLOCK_OWNER, .since = 16, .quiet = true},
};
enum { SBT_BLOCKS = sizeof sbt_blocks / sizeof sbt_blocks[0] };

static bool sbt_everybody(const void *person, const screenblock_need *need) {
    (void)person;
    return need != NULL;
}

static const screenblock_page *sbt_page_named(const char *name) {
    for (size_t index = 0; index < screens_blocks.page_count; index++) {
        if (strcmp(screens_blocks.pages[index].name, name) == 0) return &screens_blocks.pages[index];
    }
    return NULL;
}

static bool sbt_lay(const screenblock_page *page) {
    screenmerge_input input = {.table = &screens_blocks, .page = page, .club_sheet = {"", 0}, .sheet_max = SBT_SHEET_BYTES};
    input.asker = (screenmerge_asker){NULL, sbt_everybody};
    return page != NULL && screenmerge_lay(&g_sbt_page, &input, &g_sbt_room);
}

static const char *sbt_blocks_of(const char *page) {
    core_buf_t text;
    if (!sbt_lay(sbt_page_named(page)) || !core_buf_init(&text, g_sbt_text, sizeof g_sbt_text)) return "no page";
    for (uint8_t index = 0; index < g_sbt_page.count; index++) {
        if (index > 0) core_buf_put_char(&text, ' ');
        core_buf_put_str(&text, screensheet_name_text(&g_sbt_page.blocks[index].name));
    }
    return core_buf_cstr(&text);
}

static bool sbt_value_is(size_t block, const char *key, const char *value) {
    for (size_t index = 0; index < g_sbt_page.blocks[block].value_count; index++) {
        const screenmerge_value *held = &g_sbt_page.blocks[block].values[index];
        if (strcmp(held->setting->key, key) == 0) return core_str_eq(held->text, core_str_from_cstr(value));
    }
    return false;
}

static bool sbt_first_value_is(const char *page, const char *key, const char *value) {
    return sbt_lay(sbt_page_named(page)) && sbt_value_is(0, key, value);
}

static bool sbt_normal(const char *sheet) {
    core_buf_t text;
    memset(&g_sbt_sheet, 0, sizeof g_sbt_sheet);
    if (!core_buf_init(&g_sbt_sheet.kept, g_sbt_kept, sizeof g_sbt_kept)) return false;
    if (!screensheet_read(&g_sbt_sheet, core_str_from_cstr(sheet), SBT_SHEET_BYTES)) return false;
    if (g_sbt_sheet.has_order == 0 || g_sbt_sheet.kept_bytes != 0) return false;
    if (!core_buf_init(&text, g_sbt_text, sizeof g_sbt_text)) return false;
    return screensheet_write(&g_sbt_sheet, SBT_SHEET_BYTES, &text) && strcmp(core_buf_cstr(&text), sheet) == 0;
}

static void t_every_sheet_is_in_its_normal_form(ctest_t *test) {
    CHECK_EQ_U64(test, screens_blocks.page_count, 13);
    for (size_t index = 0; index < screens_blocks.page_count; index++) CHECK(test, sbt_normal(screens_blocks.pages[index].sheet));
}

static void t_each_page_laid_alone_has_its_own_blocks_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, sbt_blocks_of("tonight"), "tonight my_shifts coming");
    CHECK_EQ_STR(test, sbt_blocks_of("nights"), "coming");
    CHECK_EQ_STR(test, sbt_blocks_of("night"), "night_plan night_money");
    CHECK_EQ_STR(test, sbt_blocks_of("money_night"), "night_money night_bar night_door");
    CHECK_EQ_STR(test, sbt_blocks_of("shifts"), "my_shifts");
    CHECK_EQ_STR(test, sbt_blocks_of("menu"), "links");
    CHECK_EQ_STR(test, sbt_blocks_of("bar"), "till_changes categories");
    CHECK_EQ_STR(test, sbt_blocks_of("group"), "products");
    CHECK_EQ_STR(test, sbt_blocks_of("product"), "product");
    CHECK_EQ_STR(test, sbt_blocks_of("knowhow"), "must_read articles");
    CHECK_EQ_STR(test, sbt_blocks_of("article"), "article");
    CHECK_EQ_STR(test, sbt_blocks_of("posts"), "posts_not_sent posts_waiting posts_planned");
    CHECK_EQ_STR(test, sbt_blocks_of("post"), "post");
}

static void t_a_page_of_its_own_shows_more_than_the_first_page(ctest_t *test) {
    CHECK(test, sbt_first_value_is("nights", "rows", "40"));
    CHECK(test, sbt_first_value_is("shifts", "days", "31"));
    CHECK(test, sbt_lay(sbt_page_named("tonight")));
    CHECK(test, core_str_eq(g_sbt_page.blocks[1].values[0].text, core_str_from_cstr("14")));
    CHECK(test, core_str_eq(g_sbt_page.blocks[2].values[0].text, core_str_from_cstr("5")));
}

static void t_only_the_page_with_tonight_begins_its_nights_after_it(ctest_t *test) {
    CHECK(test, sbt_first_value_is("nights", "later", "0"));
    CHECK(test, sbt_lay(sbt_page_named("tonight")) && sbt_value_is(2, "later", "1"));
}

static void t_no_page_has_more_than_twelve_blocks_and_twelve_reads(ctest_t *test) {
    for (size_t index = 0; index < screens_blocks.page_count; index++) {
        CHECK(test, sbt_lay(&screens_blocks.pages[index]));
        CHECK(test, g_sbt_page.count >= 1 && g_sbt_page.count <= SBT_PAGE_BLOCKS);
        CHECK(test, g_sbt_page.reads <= SBT_PAGE_READS && g_sbt_page.left_out_count == 0);
    }
}

static bool sbt_title_of_a_page(const char *title) {
    for (size_t index = 0; index < screens_blocks.page_count; index++) {
        if (strcmp(screens_blocks.pages[index].title, title) == 0) return true;
    }
    return false;
}

static void t_every_block_is_sound_and_has_no_page_s_title(ctest_t *test) {
    CHECK_EQ_U64(test, screens_blocks.row_count, SBT_BLOCKS);
    for (size_t index = 0; index < screens_blocks.row_count; index++) {
        const screenblock_row *row = &screens_blocks.rows[index];
        CHECK_EQ_I64(test, screenblock_words_check(row), SCREENBLOCK_SOUND);
        CHECK(test, !sbt_title_of_a_page(row->title));
        CHECK(test, row->page_count > 0);
    }
}

static void t_who_sees_a_block_and_how_it_stands_is_the_approved_table(ctest_t *test) {
    for (size_t index = 0; index < SBT_BLOCKS && index < screens_blocks.row_count; index++) {
        const screenblock_row *row = &screens_blocks.rows[index];
        CHECK_EQ_STR(test, row->name, sbt_blocks[index].name);
        CHECK_EQ_U64(test, row->number, sbt_blocks[index].number);
        CHECK_EQ_U64(test, row->since, sbt_blocks[index].since);
        CHECK_EQ_U64(test, row->need.kind, sbt_blocks[index].need);
        CHECK(test, row->self_titled == sbt_blocks[index].self_titled && row->quiet == sbt_blocks[index].quiet);
    }
}

static bool sbt_among(const char *name, const char *const *names, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (strcmp(names[index], name) == 0) return true;
    }
    return false;
}

static void t_these_blocks_are_cards_and_only_the_shifts_stand_beside(ctest_t *test) {
    static const char *const cards[] = {"tonight", "my_shifts", "coming", "night_money", "night_bar", "night_door"};
    static const char *const besides[] = {"my_shifts"};
    for (size_t index = 0; index < screens_blocks.row_count; index++) {
        const screenblock_row *row = &screens_blocks.rows[index];
        CHECK(test, row->card == sbt_among(row->name, cards, sizeof cards / sizeof cards[0]));
        CHECK(test, row->beside == sbt_among(row->name, besides, sizeof besides / sizeof besides[0]));
    }
}

static void t_the_numbers_of_the_blocks_never_change(ctest_t *test) {
    static const char *const names[] = {"tonight", "night_plan", "my_shifts", "coming", "links"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK_EQ_STR(test, screens_blocks.rows[index].name, names[index]);
        CHECK_EQ_U64(test, screens_blocks.rows[index].number, index + 1);
        CHECK_EQ_U64(test, screens_blocks.rows[index].since, index + 1);
    }
}

static void t_a_page_holds_what_the_renderer_holds(ctest_t *test) {
    CHECK_EQ_U64(test, screens_blocks.most.parts, 480);
    CHECK_EQ_U64(test, screens_blocks.most.kept, 24576);
    CHECK_EQ_U64(test, screens_blocks.most.drawn, 380);
}

CTEST_SUITE("screens_blocks", {"every_sheet_is_in_its_normal_form", t_every_sheet_is_in_its_normal_form},
            {"each_page_laid_alone_has_its_own_blocks_in_order", t_each_page_laid_alone_has_its_own_blocks_in_order},
            {"a_page_of_its_own_shows_more_than_the_first_page", t_a_page_of_its_own_shows_more_than_the_first_page},
            {"only_the_page_with_tonight_begins_its_nights_after_it", t_only_the_page_with_tonight_begins_its_nights_after_it},
            {"no_page_has_more_than_twelve_blocks_and_twelve_reads", t_no_page_has_more_than_twelve_blocks_and_twelve_reads},
            {"every_block_is_sound_and_has_no_page_s_title", t_every_block_is_sound_and_has_no_page_s_title},
            {"who_sees_a_block_and_how_it_stands_is_the_approved_table", t_who_sees_a_block_and_how_it_stands_is_the_approved_table},
            {"these_blocks_are_cards_and_only_the_shifts_stand_beside", t_these_blocks_are_cards_and_only_the_shifts_stand_beside},
            {"the_numbers_of_the_blocks_never_change", t_the_numbers_of_the_blocks_never_change},
            {"a_page_holds_what_the_renderer_holds", t_a_page_holds_what_the_renderer_holds})

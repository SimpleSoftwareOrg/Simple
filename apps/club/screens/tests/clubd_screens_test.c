#include "apps/club/screens/clubd_screens.h"

#include <string.h>

#include "apps/club/screens/clubd_program.h"
#include "apps/club/screens/clubd_screens_room.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { SCREENS_TEXT = SCREENFILE_TEXT_BYTES + 1024, SCREENS_WHY = SCREENFILE_WHY_BYTES + 1, SCREENS_ADDRESS = 128, SCREENS_SHELF_PART = 2 };

typedef struct screens_case {
    const char *name;
    const char *from;
    const char *into;
    const char *says;
} screens_case;

static char screens_text[SCREENS_TEXT];
static char screens_why[SCREENS_WHY];

static const char *screens_said(uint8_t kind, const char *name, core_str_t text) {
    core_buf_t why;
    memset(screens_why, 0, sizeof screens_why);
    if (!core_buf_init(&why, screens_why, sizeof screens_why - 1)) return "no room";
    bool good = clubd_screens_check(&(clubd_screens_change){.name = core_str_from_cstr(name), .text = text, .kind = kind}, &why);
    if (good && core_buf_len(&why) > 0) return "words without a fault";
    return good || core_buf_len(&why) > 0 ? screens_why : "a fault without words";
}

static bool screens_edit(uint8_t kind, const screens_case *edit, core_str_t *text) {
    core_buf_t out;
    core_str_t whole = {0};
    core_str_t before = {0};
    core_str_t after = {0};
    if (!core_buf_init(&out, screens_text, sizeof screens_text) || !clubd_screens_standard(kind, core_str_from_cstr(edit->name), &whole)) return false;
    if (!core_str_split_once(whole, core_str_from_cstr(edit->from), &before, &after)) return false;
    core_buf_put_str(&out, before);
    core_buf_put_str(&out, core_str_from_cstr(edit->into));
    core_buf_put_str(&out, after);
    *text = core_buf_str(&out);
    return !core_buf_overflow(&out);
}

static void screens_all(ctest_t *test, uint8_t kind, const screens_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        core_str_t text = {0};
        CHECK_EQ_STR(test, screens_edit(kind, &cases[index], &text) ? "" : cases[index].from, "");
        const char *said = screens_said(kind, cases[index].name, text);
        if (cases[index].says[0] == '\0') CHECK_EQ_STR(test, said, "");
        CHECK_EQ_STR(test, strstr(said, cases[index].says) != NULL ? cases[index].says : said, cases[index].says);
    }
}

static uint32_t screens_count(ctest_t *test, uint8_t kind) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t count = 0;
    for (; clubd_screens_standard_at(kind, count, &name, &text); count++) {
        char own[SCREENFILE_NAME_BYTES + 1] = {0};
        core_str_t again = {0};
        memcpy(own, name.ptr, name.len <= SCREENFILE_NAME_BYTES ? name.len : 0);
        CHECK_EQ_STR(test, screens_said(kind, own, text), "");
        CHECK(test, clubd_screens_standard(kind, name, &again) && core_str_eq(again, text));
        CHECK(test, clubd_screens_standard_number(kind, name) > 0);
    }
    return count;
}

static void t_everything_that_comes_with_the_program_fits_it(ctest_t *test) {
    core_str_t text = {0};
    CHECK(test, screens_count(test, SCREENBOOK_BLOCK) >= 31);
    CHECK(test, screens_count(test, SCREENBOOK_PAGE) >= 14);
    CHECK(test, !clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("no_such"), &text));
    CHECK(test, !clubd_screens_standard(SCREENBOOK_PAGE, core_str_from_cstr("month"), &text));
    CHECK_EQ_U64(test, clubd_screens_standard_number(SCREENBOOK_BLOCK, core_str_from_cstr("no_such")), 0);
    CHECK_EQ_U64(test, clubd_screens_unfit(SIZE_MAX).len, 0);
    CHECK(test, clubd_screens_unfit(64).len > 0);
}

static void t_what_comes_with_the_program_stands_on_the_shelf(ctest_t *test) {
    static screenshelf shelf;
    CHECK_EQ_U64(test, clubd_screens_stand(&shelf).len, 0);
    CHECK(test, !shelf.full && shelf.standing == shelf.count && shelf.count * SCREENS_SHELF_PART < SCREENSHELF_SLOTS);
    CHECK_EQ_U64(test, shelf.standing_bytes <= SCREENSHELF_BYTES / SCREENS_SHELF_PART ? 0 : shelf.standing_bytes, 0);
}

static void t_a_changed_block_fits(ctest_t *test) {
    static const screens_case cases[] = {
        {"night_money", "\"title\":\"Money\"", "\"title\":\"What came in\"", ""},
        {"categories", ",\"juiRows\":true", "", ""},
        {"categories", "\"title\":\"The menu\"", "\"title\":\"What we sell\"", ""},
        {"categories", "\"aside\":true", "\"beside\":true", ""},
        {"categories", "\"card\":true,", "\"card\":true,\"leads\":[\"group waits\",\"groups wait\"],", ""},
    };
    screens_all(test, SCREENBOOK_BLOCK, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_block_may_not_say(ctest_t *test) {
    static const screens_case cases[] = {
        {"night_money", "\"name\":\"night_money\"", "\"name\":\"other\"", "name"},
        {"night_money", "money.night", "money.nights", "no read of this program"},
        {"night_money", "\"@path\":\"source\"", "\"@path\":\"sources\"", "sources"},
        {"night_money", "\"need\":[\"owner\"]", "\"need\":[\"basic\"]", "need"},
        {"night_money", "\"need\":[\"owner\"]", "\"need\":[\"boss\"]", "need"},
        {"night_money", "\"title\":\"Money\"", "\"title\":\"Money\",\"script\":\"x\"", "script"},
        {"night_money", "\"title\":\"Money\"", "\"title\":7", "title"},
        {"night_money", "\"title\":\"Money\"", "\"title\":\"A title that has more than the forty bytes of a title\"", "title"},
        {"night_money", "\"id\":\"total\"", "\"id\":\"parts\"", "twice"},
        {"night_money", "\"component\":\"Column\"", "\"component\":\"Window\"", "Window"},
        {"categories", "\"aside\":true", "\"aside\":true,\"beside\":true", "beside"},
        {"categories", "\"name\":\"groups\"", "\"name\":\"page\"", "page"},
        {"categories", "\"card\":true,", "\"leads\":[\"group waits\",\"groups wait\"],", "leads"},
        {"categories", "\"card\":true,", "\"card\":true,\"leads\":[\"group waits\"],", "leads"},
        {"categories", "\"card\":true,", "\"card\":true,\"leads\":[\"1 group\",\"groups wait\"],", "leads"},
        {"categories", "\"card\":true,", "\"card\":true,\"leads\":[\"group.\",\"groups wait\"],", "leads"},
        {"categories", "\"card\":true,", "\"card\":true,\"leads\":[\"*group*\",\"groups wait\"],", "leads"},
        {"categories", "{\"name\":\"categories\"", "[\"name\"", "JSON"},
    };
    screens_all(test, SCREENBOOK_BLOCK, cases, sizeof cases / sizeof cases[0]);
}

static const char screens_label[] = "is done at once, without a question, so its words come from the action: one Text that says only \"I have read this\"";
static const char screens_values[] = "starts what is done at once, without a question, so a screen gives it no values.";
static const char screens_about[] = "so it stands only on a screen that shows what it is about, under no juiShown but the one that asks "
                                    "whether the list is there: a Text with the column \"words\" of the list text";

static void t_what_is_done_at_once_keeps_its_words_and_its_article(ctest_t *test) {
    static const screens_case cases[] = {
        {"article", "\"title\":\"One article\"", "\"title\":\"An article\"", ""},
        {"article", "\"id\":\"warned_press\",\"component\":\"Text\",\"text\":\"I have read this\"",
         "\"id\":\"warned_press\",\"component\":\"Text\",\"text\":\"Show all pictures\"", screens_label},
        {"article", "\"text\":\"You are asked to read this.\"},{\"id\":\"warn_button\",\"component\":\"Button\",\"variant\":\"primary\","
         "\"juiBusyOnPress\":true,\"child\":\"warned_press\",\"@checks\":[{\"condition\":{\"@path\":\"to_confirm\"},"
         "\"message\":\"You have read this version.\"}],\"action\":{\"event\":{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},"
         "\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},\"named\":true}}}},{\"id\":\"warned_press\",\"component\":\"Text\","
         "\"text\":\"I have read this\"}",
         "\"text\":\"More about this.\"},{\"id\":\"warn_button\",\"component\":\"Button\",\"variant\":\"primary\",\"juiBusyOnPress\":true,"
         "\"child\":\"warned_press\",\"@checks\":[{\"condition\":{\"@path\":\"to_confirm\"},\"message\":\"You have read this version.\"}],"
         "\"action\":{\"event\":{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},"
         "\"named\":true}}}},{\"id\":\"warned_press\",\"component\":\"Text\",\"text\":\"Show all pictures\"}", screens_label},
        {"article", "\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_next\"}}}",
         "\"event\":{\"name\":\"knowhow.read\",\"context\":{\"article\":7,\"version\":1}}", screens_values},
        {"article", "\"id\":\"ln\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}",
         "\"id\":\"ln\",\"component\":\"Divider\"", screens_about},
        {"article", "\"id\":\"text\",\"component\":\"Column\"",
         "\"id\":\"text\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiEqual\",\"args\":"
         "{\"a\":{\"@path\":\"confirm\"},\"b\":\"read\"}}", screens_about},
        {"categories", "\"children\":[\"calm\",\"groups\"]}",
         "\"children\":[\"calm\",\"groups\",\"zz\"]},"
         "{\"id\":\"zz\",\"component\":\"Button\",\"child\":\"zt\","
         "\"action\":{\"event\":{\"name\":\"knowhow.read\",\"context\":{\"article\":7,\"version\":1}}}},"
         "{\"id\":\"zt\",\"component\":\"Text\",\"text\":\"I have read this\"}", screens_values},
    };
    screens_all(test, SCREENBOOK_BLOCK, cases, sizeof cases / sizeof cases[0]);
}

static uint32_t screens_starts(const screendoc_rules *rules, const char *read) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < rules->press_count; index++) {
        const screendoc_at_once *once = rules->presses[index].at_once;
        count += once != NULL && core_str_eq(core_str_from_cstr(once->read), core_str_from_cstr(read)) ? 1u : 0u;
    }
    return count;
}

static uint32_t screens_taps(const rows_table *table) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < table->column_count; index++) {
        count += core_str_eq(core_str_from_cstr(table->columns[index].name), core_str_from_cstr("tap")) ? 1u : 0u;
    }
    return count;
}

static void t_each_row_with_a_tap_belongs_to_one_action(ctest_t *test) {
    const screendoc_rules *rules = clubd_program()->documents;
    CHECK(test, screendoc_rules_sound(rules));
    for (uint32_t index = 0; index < rules->read_count; index++) {
        const screendoc_read *read = &rules->reads[index];
        CHECK_EQ_U64(test, screens_taps(read->table), screens_starts(rules, read->name));
    }
}

static void t_a_text_that_is_too_long_is_refused(ctest_t *test) {
    const screens_case edit = {"categories", "\"title\":", " \"title\":", ""};
    core_str_t text = {0};
    CHECK(test, screens_edit(SCREENBOOK_BLOCK, &edit, &text) && text.len < SCREENFILE_TEXT_BYTES);
    memset(screens_text + text.len, ' ', sizeof screens_text - text.len);
    CHECK_EQ_STR(test, screens_said(SCREENBOOK_BLOCK, "categories", (core_str_t){screens_text, SCREENFILE_TEXT_BYTES}), "");
    CHECK(test, strstr(screens_said(SCREENBOOK_BLOCK, "categories", (core_str_t){screens_text, SCREENFILE_TEXT_BYTES + 1}), "32768") != NULL);
    CHECK(test, screens_said(SCREENBOOK_BLOCK, "categories", (core_str_t){0})[0] != '\0');
    CHECK(test, screens_said(7, "categories", text)[0] != '\0');
}

static void t_a_changed_page_fits_and_keeps_where_it_stands(ctest_t *test) {
    static const screens_case cases[] = {
        {"nights", "{\"block\":\"month\"},{\"block\":\"earlier_nights\"}",
         "{\"block\":\"earlier_nights\",\"title\":\"Before\"},"
         "{\"block\":\"month\",\"width\":\"half\"}", ""},
        {"nights", "\"title\":\"Nights\"", "\"title\":\"All nights\"", ""},
        {"nights", "\"address\":\"/nights\"", "\"address\":\"/evenings\"", "address"},
        {"night", "\"thing\":\"night\"", "\"thing\":\"evening\"", "address"},
        {"nights", "\"block\":\"month\"", "\"block\":\"Month!\"", "blocks[0].block: is no name of a block."},
        {"nights", "\"block\":\"month\"", "\"block\":\"month\",\"width\":\"huge\"", "width"},
        {"nights", "\"place\":2", "\"place\":0", "menu.place"},
        {"shifts", "\"place\":5", "\"place\":0", "menu.with.place"},
        {"shifts", "\"page\":\"money\"", "\"page\":\"\"", "menu.with.page"},
        {"shifts", "\"page\":\"money\"", "\"page\":\"no_such_page\"", ""},
        {"nights", "\"icon\":\"calendarToday\"", "\"icon\":\"no_such\"", "menu.icon: is no icon"},
        {"night", "\"need\":[\"basic\"]", "\"need\":[\"basic\"],\"menu\":{\"place\":9,\"icon\":\"home\"}", "menu"},
        {"shifts", "\"days\":\"31\"", "\"days\":31", "settings"},
        {"nights", "{\"block\":\"month\"},{\"block\":\"earlier_nights\"}", "", "blocks: names no block, so the page would be empty."},
        {"tonight", "{\"block\":\"tonight\"},{\"block\":\"keys_now\"},{\"block\":\"till_check\"},"
         "{\"block\":\"waits\"},{\"block\":\"next_shift\"}", "", "blocks: names no block"},
        {"nights", "\"block\":\"month\"", "\"block\":\"no_such\"", "blocks: no_such is not there. A page names blocks of the program or kept ones."},
        {"tonight", "\"need\":[\"basic\"]", "\"need\":[\"owner\"]", "need: the first page stays open to everybody: [\"basic\"]."},
        {"tonight", "\"need\":[\"basic\"]", "\"need\":[\"stock 1\"]", "need: the first page stays open to everybody: [\"basic\"]."},
        {"nights", "\"need\":[\"basic\"]", "\"need\":[\"owner\"]", ""},
    };
    screens_all(test, SCREENBOOK_PAGE, cases, sizeof cases / sizeof cases[0]);
}

static const char *screens_page_at(const char *address) {
    core_buf_t out;
    if (!core_buf_init(&out, screens_text, sizeof screens_text)) return "no room";
    core_buf_put_str(&out, core_str_from_cstr("{\"name\":\"to_order\",\"title\":\"To order\",\"address\":\""));
    core_buf_put_str(&out, core_str_from_cstr(address));
    core_buf_put_str(&out, core_str_from_cstr("\",\"need\":[\"basic\"],\"menu\":{\"place\":8,\"icon\":\"localBar\"},"
                                                "\"blocks\":[{\"block\":\"categories\"}]}\n"));
    return screens_said(SCREENBOOK_PAGE, "to_order", core_buf_str(&out));
}

static void t_a_new_page_stands_where_nothing_stands(ctest_t *test) {
    static const char *const good[] = {"/to-order", "/p/to-order", "/to_order/this/week"};
    static const char *const bad[] = {"/bar",   "/night/{night}", "/bar/{till}", "/look", "/press", "/app/x", "/ui/x",   "/pic/x",
                                      "/Order", "/to order",      "to-order",    "",      "/a//b",  "/a/",    "/a?b=1", "/{anything}"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK_EQ_STR(test, screens_page_at(good[index]), "");
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_STR(test, strstr(screens_page_at(bad[index]), "address") != NULL ? "" : bad[index], "");
    }
    CHECK(test, strstr(screens_page_at("/bar"), "another page") != NULL);
    CHECK(test, strstr(screens_page_at("/press"), "keeps this address") != NULL);
}

static const char *screens_tried(uint8_t kind, const char *name, core_str_t text, uint32_t number) {
    static char address[SCREENS_ADDRESS];
    core_buf_t out;
    memset(address, 0, sizeof address);
    if (!core_buf_init(&out, address, sizeof address - 1)) return "no room";
    const clubd_screens_try tried = {.today = core_str_from_cstr("2027-01-15"), .name = core_str_from_cstr(name), .text = text, .number = number, .kind = kind};
    return clubd_screens_try_address(&tried, &out) ? address : "none";
}

static void t_a_try_has_an_address(ctest_t *test) {
    core_str_t text = {0};
    CHECK(test, clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("month"), &text));
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_BLOCK, "month", text, 12), "/nights?try=12");
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_BLOCK, "brand_new", text, 12), "/menu?try=12");
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_BLOCK, "night_plan", text, 12), "/night/2027-01-15?try=12 (with any other day too)");
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_BLOCK, "product", text, 12), "/bar/{till}?try=12 (open one of these pages and put ?try=12 behind its address)");
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_BLOCK, "month", text, 0), "none");
    CHECK_EQ_STR(test, screens_page_at("/to-order"), "");
    size_t length = 0;
    while (length < sizeof screens_text && screens_text[length] != '\n') length++;
    core_str_t page = {screens_text, length};
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_PAGE, "to_order", page, UINT32_MAX), "/to-order?try=4294967295");
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_PAGE, "to_order", text, 3), "none");
    CHECK(test, clubd_screens_standard(SCREENBOOK_PAGE, core_str_from_cstr("money_night"), &text));
    CHECK_EQ_STR(test, screens_tried(SCREENBOOK_PAGE, "money_night", text, 3), "/night/2027-01-15/money?try=3 (with any other day too)");
}

static void t_a_room_that_is_too_small_is_refused(ctest_t *test) {
    static clubd_screens_room room;
    CHECK(test, clubd_screens_open(&room, sizeof room - 1U) == NULL && clubd_screens_open(NULL, sizeof room) == NULL);
    CHECK(test, room.program.program.looks == NULL);
    CHECK(test, clubd_screens_open(&room, sizeof room) == &room && room.program.program.looks != NULL);
}

CTEST_SUITE("clubd_screens", {"everything_that_comes_with_the_program_fits_it", t_everything_that_comes_with_the_program_fits_it},
            {"what_comes_with_the_program_stands_on_the_shelf", t_what_comes_with_the_program_stands_on_the_shelf},
            {"a_changed_block_fits", t_a_changed_block_fits},
            {"what_a_block_may_not_say", t_what_a_block_may_not_say},
            {"what_is_done_at_once_keeps_its_words_and_its_article", t_what_is_done_at_once_keeps_its_words_and_its_article},
            {"each_row_with_a_tap_belongs_to_one_action", t_each_row_with_a_tap_belongs_to_one_action},
            {"a_text_that_is_too_long_is_refused", t_a_text_that_is_too_long_is_refused},
            {"a_changed_page_fits_and_keeps_where_it_stands", t_a_changed_page_fits_and_keeps_where_it_stands},
            {"a_new_page_stands_where_nothing_stands", t_a_new_page_stands_where_nothing_stands},
            {"a_try_has_an_address", t_a_try_has_an_address},
            {"a_room_that_is_too_small_is_refused", t_a_room_that_is_too_small_is_refused})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { SAME_TEXT = 1048576, SAME_LETTERS = 16, SAME_WIDE_ROWS = 40, SAME_WIDE_KEYS = 21, SAME_ROW = 1024 };

static char same_text[SAME_TEXT];
static core_buf_t same_all;
static uint32_t same_missing;

static core_str_t same_str(const char *words) {
    return core_str_from_cstr(words);
}

static void same_begin(void) {
    (void)core_buf_init(&same_all, same_text, sizeof same_text);
    same_missing = 0;
}

static void same_page(page_kit *kit) {
    bool good = kit != NULL && page_kit_write(kit);
    if (!good) same_missing++;
    if (good) core_buf_put_str(&same_all, same_str(page_kit_lines()));
}

static const char *same_sum(void) {
    static char letters[SAME_LETTERS + 1];
    uint8_t sum[SHA256_BYTES];
    core_str_t all = core_buf_str(&same_all);
    if (core_buf_overflow(&same_all) || !sha256_of(all.ptr, all.len, sum)) return "too much";
    for (uint32_t index = 0; index < SAME_LETTERS; index++) {
        letters[index] = "0123456789abcdef"[index % 2 == 0 ? sum[index / 2] / 16 : sum[index / 2] % 16];
    }
    return letters;
}

static page_kit *same_today(void) {
    const char *document = screendoc_kit_edited(page_kit_today(),
                                                 (screendoc_kit_edit){"\"read\":\"desk.waiting\",\"rows\":8", "\"read\":\"desk.waiting\",\"rows\":40"});
    document = screendoc_kit_edited(document, (screendoc_kit_edit){"\"diary.upcoming\",\"rows\":5", "\"diary.upcoming\",\"rows\":40"});
    return page_kit_begin(document);
}

static page_kit *same_rows(uint32_t count, const char *post) {
    const char *const units[PAGE_KIT_SOURCES] = {page_kit_alert, post, page_kit_shift, page_kit_night};
    page_kit *kit = same_today();
    for (uint32_t index = 0; kit != NULL && index < PAGE_KIT_SOURCES; index++) {
        kit->sources[index].rows = page_kit_rows(units[index], 0, count);
        kit->sources[index].state = SCREENFRAME_ROWS;
    }
    return kit;
}

static void t_lists_of_every_length_are_the_same(ctest_t *test) {
    static const uint32_t counts[] = {1, 2, 5, 8, 9, 20, 39, 40, 41};
    same_begin();
    for (size_t index = 0; index < sizeof counts / sizeof *counts; index++) same_page(same_rows(counts[index], page_kit_post));
    CHECK_EQ_U64(test, same_missing, 0);
    CHECK_EQ_STR(test, same_sum(), "f170c54a98478534");
}

static void t_long_lists_are_cut_in_the_same_place(ctest_t *test) {
    static const uint32_t counts[] = {1, 3, 8, 14, 40};
    same_begin();
    for (size_t index = 0; index < sizeof counts / sizeof *counts; index++) same_page(same_rows(counts[index], page_kit_long));
    CHECK_EQ_U64(test, same_missing, 0);
    CHECK_EQ_STR(test, same_sum(), "c531533a077a5458");
}

static void t_every_state_is_the_same(ctest_t *test) {
    same_begin();
    for (uint32_t index = 0; index < 5 * PAGE_KIT_SOURCES; index++) {
        page_kit *kit = same_rows(3, page_kit_post);
        for (uint32_t source = 0; kit != NULL && source < PAGE_KIT_SOURCES; source++) {
            if (index / 5 != source && index / 5 != 0) continue;
            kit->sources[source].state = index % 5 & UINT8_MAX;
            if (index % 5 == SCREENFRAME_NONE) kit->sources[source].rows = NULL;
        }
        same_page(kit);
    }
    CHECK_EQ_U64(test, same_missing, 0);
    CHECK_EQ_STR(test, same_sum(), "fa532e690e1fc135");
}

static void t_a_later_start_is_the_same(ctest_t *test) {
    same_begin();
    for (uint32_t index = 0; index < 16; index++) {
        page_kit *kit = same_rows(index < 8 ? 6 : 40, page_kit_post);
        for (uint32_t source = 0; kit != NULL && source < PAGE_KIT_SOURCES; source++) {
            kit->sources[source].before = index % 2 == 1 ? 12 : 0;
            kit->sources[source].gone = index / 2 % 2 == 1;
            kit->sources[source].cut = index / 4 % 2 == 1;
        }
        if (kit != NULL) kit->page.next_answered = index % 3 != 0;
        same_page(kit);
    }
    CHECK_EQ_U64(test, same_missing, 0);
    CHECK_EQ_STR(test, same_sum(), "385f1177c10f4eeb");
}

static page_kit *same_dressed(uint32_t count) {
    static const screenframe_tab tabs[] = {{.screen = {"today", 5}, .title = {"Today", 5}, .icon = {"home", 4}},
                                           {.screen = {"week", 4}, .title = {"Week", 4}, .icon = {"info", 4}}};
    static const screenframe_link links[] = {{.words = {"Notes", 5}, .address = {"https://example.org/notes", 25}}};
    page_kit *kit = same_rows(count, page_kit_post);
    if (kit == NULL) return NULL;
    kit->page.tabs = tabs;
    kit->page.tab_count = 2;
    kit->page.notes = &page_kit_unseen;
    kit->page.note_count = 1;
    kit->page.links = links;
    kit->page.link_count = 1;
    kit->page.title = same_str("Tonight");
    kit->page.read_at = same_str("23:40");
    kit->page.shown = same_str("page");
    kit->page.said = kit->page.maker = same_str("Ash \"~' Linden");
    kit->page.alerts = (screenframe_alerts){.read = same_str("desk.alerts"), .open = 12, .state = SCREENFRAME_ROWS};
    return kit;
}

static void t_a_page_with_everything_around_it_is_the_same(ctest_t *test) {
    static const uint32_t counts[] = {1, 8, 40};
    same_begin();
    for (size_t index = 0; index < sizeof counts / sizeof *counts; index++) {
        page_kit *kit = same_dressed(counts[index]);
        same_page(kit);
        if (kit != NULL) kit->page.trying = true;
        same_page(kit);
    }
    CHECK_EQ_U64(test, same_missing, 0);
    CHECK_EQ_STR(test, same_sum(), "144fd15da581b71f");
}

static const char *same_wide_row(void) {
    static char row[SAME_ROW];
    core_buf_t out;
    (void)core_buf_init(&out, row, sizeof row);
    core_buf_put_str(&out, same_str("{\"id\":\"n#\",\"title\":\"Good\""));
    for (uint32_t key = 0; key < SAME_WIDE_KEYS; key++) {
        core_buf_put_str(&out, same_str(",\"a"));
        core_buf_put_char(&out, "abcdefghijklmnopqrstuvwxyz"[key]);
        core_buf_put_str(&out, same_str("\":\"abc\""));
    }
    core_buf_put_char(&out, '}');
    return core_buf_cstr(&out);
}

static void t_a_full_list_of_wide_rows_stays_full(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights_of_the_coming_wee/rows\",\"componentId\":\"night\"}},"
        "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}";
    page_kit *kit = page_kit_begin(screendoc_kit_small("\"nights_of_the_coming_wee\":{\"read\":\"diary.upcoming\"}", parts));
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.source_count = 1;
    kit->sources[0].rows = page_kit_rows(same_wide_row(), 0, SAME_WIDE_ROWS);
    kit->sources[0].state = SCREENFRAME_ROWS;
    same_begin();
    same_page(kit);
    CHECK_EQ_U64(test, page_kit_shown(kit, "nights_of_the_coming_wee"), SAME_WIDE_ROWS);
    CHECK_EQ_STR(test, same_sum(), "06f23257413f5e18");
}

CTEST_SUITE("screenframe_same", {"lists_of_every_length_are_the_same", t_lists_of_every_length_are_the_same},
            {"long_lists_are_cut_in_the_same_place", t_long_lists_are_cut_in_the_same_place},
            {"every_state_is_the_same", t_every_state_is_the_same}, {"a_later_start_is_the_same", t_a_later_start_is_the_same},
            {"a_page_with_everything_around_it_is_the_same", t_a_page_with_everything_around_it_is_the_same},
            {"a_full_list_of_wide_rows_stays_full", t_a_full_list_of_wide_rows_stays_full})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static core_str_t test_str(const char *words) {
    return core_str_from_cstr(words);
}

static core_str_t test_long(char letter, size_t bytes) {
    static char words[1024];
    memset(words, letter, sizeof words);
    return (core_str_t){.ptr = words, .len = bytes};
}

static void t_a_page_of_twelve_blocks_holds_every_name_once(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"),
                 "_head _notes _b1 _b2 _b3 _b4 _b5 _b6 _b7 _b8 _b9 _b10 _b11 _b12 _quiet _who _answers");
    CHECK(test, kit->turns == 0 && kit->folds == 0 && kit->puts == 12);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b12/nights/rows/1/title"), "Night 1");
    CHECK_EQ_U64(test, json_len(kit->data), 3 + 12);
}

static void t_a_page_of_thirteen_blocks_is_refused(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(13);
    CHECK(test, !blockpage_kit_write(kit) && kit->puts == 0);
    kit = blockpage_kit_begin(12);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, !blockpage_kit_put(kit, 12) && blockpage_kit_build()->count == 12);
    CHECK(test, blockpage_kit_close(kit) && kit->end.verdict == BLOCKPAGE_FITS);
}

static blockpage_verdict test_verdict(blockpage_kit *kit) {
    return blockpage_kit_close(kit) ? kit->end.verdict : BLOCKPAGE_SPOILT;
}

static void t_blocks_come_in_their_order(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    CHECK(test, blockpage_open(blockpage_kit_build(), &kit->page));
    CHECK(test, !blockpage_kit_put(kit, 1));
    CHECK(test, blockpage_kit_put(kit, 0));
    CHECK(test, !blockpage_kit_put(kit, 2));
    CHECK(test, blockpage_kit_put(kit, 1));
    CHECK_EQ_U64(test, test_verdict(kit), BLOCKPAGE_SPOILT);
    CHECK(test, blockpage_kit_put(kit, 2));
    CHECK_EQ_U64(test, test_verdict(kit), BLOCKPAGE_FITS);
}

static void t_a_block_put_again_takes_the_later_ones_away(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    CHECK(test, blockpage_kit_write(kit));
    kit->count = 1;
    CHECK(test, blockpage_kit_put(kit, 1));
    CHECK_EQ_U64(test, blockpage_kit_build()->count, 2);
    CHECK_EQ_U64(test, test_verdict(kit), BLOCKPAGE_SPOILT);
    CHECK(test, blockpage_kit_put(kit, 2));
    CHECK_EQ_U64(test, test_verdict(kit), BLOCKPAGE_FITS);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 2);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b3/nights/rows")), 1);
}

static const char *test_stamp(uint32_t count, screenframe_state state) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->rows.state = state & UINT8_MAX;
    kit->count = count;
    kit->blocks[1].quiet = true;
    return blockpage_kit_write(kit) ? blockpage_kit_stamp() : "no page";
}

static void t_the_stamp_is_the_same_for_every_number_of_rows_and_state(ctest_t *test) {
    const char *stamp = test_stamp(1, SCREENFRAME_ROWS);
    CHECK_EQ_U64(test, strlen(stamp), 16);
    CHECK_EQ_STR(test, test_stamp(40, SCREENFRAME_ROWS), stamp);
    CHECK_EQ_STR(test, test_stamp(0, SCREENFRAME_NONE), stamp);
    CHECK_EQ_STR(test, test_stamp(0, SCREENFRAME_FAILED), stamp);
}

static void t_the_stamp_follows_the_arrangement_and_not_the_notes(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->blocks[1].foot = test_str("One more is a draft");
    CHECK(test, blockpage_kit_write(kit));
    const char *stamp = blockpage_kit_stamp();
    kit->notes[0] = (blockpage_note){.name = test_str("try"), .words = test_str("This is a try."), .warns = true};
    kit->page.note_count = 1;
    kit->page.as_of = test_str("23:40");
    CHECK(test, blockpage_kit_write(kit));
    const char *later = blockpage_kit_stamp();
    kit->page.as_of = test_str("23:41");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), later);
    kit->page.as_of = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    kit->blocks[1].title = test_str("Other nights");
    kit->blocks[1].mark = BLOCKPAGE_NEW;
    kit->blocks[1].foot = test_str("Two more are drafts");
    kit->page.title = test_str("Tomorrow");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    kit->blocks[1].quiet = true;
    CHECK(test, blockpage_kit_write(kit) && strcmp(blockpage_kit_stamp(), stamp) != 0);
}

static void t_a_block_that_fails_leaves_the_page_whole(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(5);
    kit->documents[0] = "no document";
    kit->blocks[1].key = test_str("Night");
    kit->blocks[2].key = test_str("b4");
    kit->blocks[4].source_count = 1;
    kit->blocks[4].title = test_str("Late nights");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _b1 _line__1 _b4 _line__3 _b5 _quiet _who _answers");
    CHECK(test, strcmp(blockpage_kit_words(kit, "b1/_line"), "Coming nights: could not be shown just now. Load the page again.") == 0);
    CHECK(test, strcmp(blockpage_kit_words(kit, "b5/_line"), "Late nights: could not be shown just now. Load the page again.") == 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b4/nights/rows")), 2);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "line__3/_line"), "Coming nights: could not be shown just now. Load the page again.");
    CHECK_EQ_U64(test, json_len(kit->data), 3 + 5);
}

static void t_the_longest_names_stand_and_one_letter_more_does_not(ctest_t *test) {
    static const char *const good[] = {"b1", "b99999", "b10x2", "b99999x9"};
    static const char *const bad[] = {"b", "b0", "b01", "b100000", "b1x1", "b1x", "b1x22", "b1y2", "c1", "b99999x99"};
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        kit->blocks[0].key = test_str(good[index]);
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_at(kit, good[index]) != NULL);
    }
    for (size_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        kit->blocks[0].key = test_str(bad[index]);
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_line__0") != NULL);
    }
}

static void t_a_title_of_161_letters_is_cut_with_a_sign(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->blocks[0].title = kit->page.title = test_long('a', 160);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, strlen(blockpage_kit_words(kit, "b1/_title")), strlen("### ") + 160);
    CHECK_EQ_U64(test, strlen(blockpage_kit_words(kit, "_/title")), strlen("# ") + 160);
    kit->blocks[0].title = kit->page.title = test_long('a', 161);
    CHECK(test, blockpage_kit_write(kit));
    const char *words = blockpage_kit_words(kit, "b1/_title");
    CHECK_EQ_U64(test, strlen(words), strlen("### ") + 160);
    CHECK_EQ_STR(test, words + strlen("### ") + 156, "a\u2026");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/title") + strlen("# ") + 156, "a\u2026");
}

static void t_words_of_the_page_are_cleaned(ctest_t *test) {
    static const struct {
        const char *given;
        const char *shown;
    } cases[] = {
        {"Two\nlines", "# Two lines"},         {"\n\tTo\u202enight ", "# Tonight"}, {"Late\u2028night", "# Late night"},
        {"Late\u200b night\x7f", "# Late night"}, {"Ni\xffght", "# Ni?ght"},         {"\u2764\ufe0f", "# \u2764\ufe0f"},
        {"\u202e", "# This page"},             {"", "# This page"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        kit->page.title = test_str(cases[index].given);
        kit->page.as_of = test_str("23\n40");
        kit->page.owners = test_str("Lin\u202eden");
        kit->rows.state = SCREENFRAME_DENIED;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/title"), cases[index].shown);
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/as_of"), "As of 23 40");
        CHECK(test, blockpage_kit_shows(kit, "Linden can give it to you."));
    }
}

static void t_words_of_a_block_are_cleaned(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->rows.state = SCREENFRAME_NONE;
    kit->blocks[0].quiet = true;
    kit->blocks[0].title = test_str("Co\u202eming\nnights");
    kit->blocks[0].foot = test_str("One\ndraft");
    kit->blocks[1].folded = true;
    kit->blocks[1].line = test_str("2 of\n4 done");
    kit->blocks[2].title = test_str("\u200b");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_foot"), "One draft");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_line"), "2 of 4 done");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b3/_line"), "A part of this page could not be shown just now. Load the page again.");
}

static void t_a_page_needs_an_address_and_a_person(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->page.route = test_str("nights");
    CHECK(test, !blockpage_kit_write(kit));
    kit->page.route = test_str("//elsewhere");
    CHECK(test, !blockpage_kit_write(kit));
    kit = blockpage_kit_begin(1);
    kit->page.person = (core_str_t){0};
    CHECK(test, !blockpage_kit_write(kit));
    kit->page.person = test_str("\u200b");
    CHECK(test, !blockpage_kit_write(kit));
}

static void t_a_page_of_no_blocks_says_so(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(0);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _quiet _who _answers");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "There is nothing on this page yet.");
}

static void t_a_page_of_no_blocks_says_the_words_of_its_caller(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(0);
    kit->page.empty = test_str("There is no such\npage for you.");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "There is no such page for you.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 1);
}

static void t_a_block_says_what_is_missing_in_it(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    CHECK(test, blockpage_kit_write(kit));
    const char *stamp = blockpage_kit_stamp();
    kit->blocks[1].missing = test_str("Not shown to you:\npay.");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_state/0/text"), "Not shown to you: pay.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_state")), 0);
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    kit->denied = 2;
    CHECK(test, blockpage_kit_write(kit) && !blockpage_kit_shows(kit, "Not shown to you"));
    kit->denied = 0;
    kit->rows.state = SCREENFRAME_NONE;
    kit->blocks[0].quiet = kit->blocks[1].quiet = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/_seen")), 1);
}

static void t_a_title_stands_above_its_block(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->blocks[1].mark = BLOCKPAGE_NEW;
    kit->blocks[1].foot = test_str("Two more are drafts");
    kit->blocks[2].self_titled = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__title _b1__state b1__root");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__title _b2__state b2__root _b2__foot");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b3"), "_b3__rule _b3__state b3__root");
    CHECK(test, strcmp(blockpage_kit_words(kit, "b1/_title"), "### Coming nights") == 0);
    CHECK(test, strcmp(blockpage_kit_words(kit, "b2/_title"), "### Coming nights \u00b7 New") == 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_foot"), "Two more are drafts");
}

static void t_a_folded_block_is_its_line(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->blocks[1].folded = true;
    kit->documents[1] = "none is needed";
    kit->blocks[1].line = test_str("2 of 4 steps done");
    kit->blocks[1].open = test_str("/nights/close");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__line _b2__open");
    CHECK(test, blockpage_kit_shows(kit, "\"name\":\"_go./nights/close\""));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_open"), "Open Coming nights");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_line"), "2 of 4 steps done");
    const char *stamp = blockpage_kit_stamp();
    kit->blocks[1].line = test_str("3 of 4 steps done");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    kit->blocks[1].line = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_b2__line") != NULL && blockpage_kit_part(kit, "b2__root") == NULL);
}

static void t_a_quiet_block_with_nothing_is_named_in_the_last_line(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->blocks[1].quiet = true;
    kit->blocks[2].quiet = true;
    kit->blocks[2].title = test_str("Please read");
    kit->rows.state = SCREENFRAME_NONE;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights, Please read.");
    CHECK(test, json_type(blockpage_kit_at(kit, "b2/_seen")) == JSON_ARRAY && json_len(blockpage_kit_at(kit, "b2/_seen")) == 0);
    CHECK(test, blockpage_kit_at(kit, "b1/_seen") == NULL);
    kit->blocks[1].quiet = BLOCKPAGE_QUIET_UNNAMED;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Please read.");
    CHECK(test, blockpage_kit_at(kit, "b2/_seen") != NULL && json_len(blockpage_kit_at(kit, "b2/_seen")) == 0);
    kit->rows.state = SCREENFRAME_FAILED;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/_seen")), 1);
}

static void t_a_state_is_said_in_the_block(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->rows.state = SCREENFRAME_FAILED;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_state/0/text"), "The nights could not be read just now. Load the page again.");
    CHECK(test, blockpage_kit_part(kit, "b1__root") != NULL);
    kit->rows.state = SCREENFRAME_DENIED;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_state/0/text"), "You do not have access to the calendar. Linden can give it to you.");
    CHECK(test, blockpage_kit_part(kit, "b1__root") == NULL && blockpage_kit_part(kit, "_b1__title") != NULL);
    kit->rows.state = SCREENFRAME_NONE;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/none/0/text"), "No night.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/may")), 1);
}

static blockpage_kit *test_denied(bool folded) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    blockpage_block *block = &kit->blocks[1];
    block->foot = test_str("Marked foot");
    block->line = test_str("Marked line");
    block->open = test_str("/marked");
    block->mark = BLOCKPAGE_NEW;
    block->folded = folded;
    block->quiet = true;
    block->self_titled = true;
    kit->documents[1] = kit->documents[0];
    kit->units[1] = "{\"id\":\"marked#\",\"title\":\"Marked row\"}";
    kit->counts[1] = 40;
    kit->denied = 2;
    kit->rows.name = test_str("Marked source");
    kit->rows.many = test_str("marked rows");
    kit->rows.cut = true;
    return kit;
}

static void t_a_closed_block_names_no_owner(ctest_t *test) {
    blockpage_kit *kit = test_denied(false);
    kit->page.closed = test_str("Not for this login: ");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_state/0/text"), "Not for this login: the calendar.");
    CHECK(test, !blockpage_kit_shows(kit, "Linden"));
}

static void t_a_denied_block_says_only_its_title_and_who_can_open_it(ctest_t *test) {
    for (uint32_t folded = 0; folded < 2; folded++) {
        blockpage_kit *kit = test_denied(folded == 1);
        kit->blocks[0].folded = true;
        kit->blocks[0].line = test_str("Two nights");
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2__body"), "_b2__rule _b2__title _b2__state");
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_title"), "### Coming nights");
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_state/0/text"), "You do not have access to the calendar. Linden can give it to you.");
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2")), 3);
        CHECK(test, !blockpage_kit_shows(kit, "arked"));
        CHECK(test, !blockpage_kit_shows(kit, "nights\":{"));
        CHECK(test, !blockpage_kit_shows(kit, "New"));
        CHECK(test, !blockpage_kit_shows(kit, "40"));
    }
}

static void t_a_denied_line_without_a_document_says_nothing_of_it(ctest_t *test) {
    static const screenframe_source denied[] = {{.name = {"Marked source", 13}, .state = SCREENFRAME_DENIED}};
    blockpage_kit *kit = test_denied(true);
    kit->blocks[0].folded = true;
    kit->blocks[0].line = test_str("Two nights");
    kit->documents[1] = NULL;
    kit->blocks[1].sources = denied;
    kit->blocks[1].source_count = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_line"), "You do not have access to this. Linden can give it to you.");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b2"), "_b2__rule _b2__line");
    CHECK(test, !blockpage_kit_shows(kit, "arked"));
}

static void blockpage_check_closed_clean(ctest_t *test, const blockpage_kit *kit) {
    CHECK(test, !blockpage_kit_shows(kit, "arked") && !blockpage_kit_shows(kit, "40"));
    CHECK(test, !blockpage_kit_shows(kit, "role") && !blockpage_kit_shows(kit, "Claude"));
}

static void t_a_closed_block_tells_nothing_but_the_area(ctest_t *test) {
    static const screenframe_source with_area[] = {
        {.name = {"Marked source", 13}, .area = {"the calendar", 12}, .state = SCREENFRAME_DENIED}};
    static const screenframe_source no_area[] = {
        {.name = {"Marked source", 13}, .state = SCREENFRAME_DENIED}};
    blockpage_kit *kit = test_denied(false);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_state/0/text"),
                 "You do not have access to the calendar. Linden can give it to you.");
    blockpage_check_closed_clean(test, kit);
    kit->page.owners = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_state/0/text"),
                 "You do not have access to the calendar. Ask an owner of the club.");
    kit->documents[1] = NULL;
    kit->blocks[1].sources = with_area;
    kit->blocks[1].source_count = 1;
    kit->page.owners = test_str("Linden");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_line"),
                 "You do not have access to the calendar. Linden can give it to you.");
    blockpage_check_closed_clean(test, kit);
    kit->blocks[1].sources = no_area;
    kit->page.owners = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/_line"),
                 "You do not have access to this. Ask an owner of the club.");
}

static void t_a_closed_block_fits_longest_area_and_owner(ctest_t *test) {
    static char area_bytes[160];
    static char owner_bytes[512];
    screenframe_source long_area[] = {
        {.name = {"Marked source", 13}, .area = {area_bytes, sizeof area_bytes}, .state = SCREENFRAME_DENIED}};
    memset(area_bytes, 'a', sizeof area_bytes);
    memset(owner_bytes, 'o', sizeof owner_bytes);
    blockpage_kit *kit = test_denied(true);
    kit->documents[1] = NULL;
    kit->blocks[1].sources = long_area;
    kit->blocks[1].source_count = 1;
    kit->page.owners = (core_str_t){.ptr = owner_bytes, .len = sizeof owner_bytes};
    CHECK(test, blockpage_kit_write(kit));
    const char *line = blockpage_kit_words(kit, "b2/_line");
    CHECK_EQ_U64(test, strlen(line), 720);
    CHECK(test, strstr(line, " can give it to you.") != NULL);
    CHECK(test, !blockpage_kit_shows(kit, "arked"));
}

static void t_only_paths_of_the_document_get_its_key(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
        "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"/a ${title}\"}}}";
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__root__head b1__root__rows b1__root__more");
    CHECK(test, blockpage_kit_shows(kit, "\"children\":{\"path\":\"/b1/nights/rows\",\"componentId\":\"b1__night\"}"));
    CHECK(test, blockpage_kit_shows(kit, "\"args\":{\"value\":\"/a ${title}\"}"));
}

CTEST_SUITE("blockpage", {"a_page_of_twelve_blocks_holds_every_name_once", t_a_page_of_twelve_blocks_holds_every_name_once},
            {"a_page_of_thirteen_blocks_is_refused", t_a_page_of_thirteen_blocks_is_refused},
            {"blocks_come_in_their_order", t_blocks_come_in_their_order},
            {"a_block_put_again_takes_the_later_ones_away", t_a_block_put_again_takes_the_later_ones_away},
            {"the_stamp_is_the_same_for_every_number_of_rows_and_state", t_the_stamp_is_the_same_for_every_number_of_rows_and_state},
            {"the_stamp_follows_the_arrangement_and_not_the_notes", t_the_stamp_follows_the_arrangement_and_not_the_notes},
            {"a_block_that_fails_leaves_the_page_whole", t_a_block_that_fails_leaves_the_page_whole},
            {"the_longest_names_stand_and_one_letter_more_does_not", t_the_longest_names_stand_and_one_letter_more_does_not},
            {"a_title_of_161_letters_is_cut_with_a_sign", t_a_title_of_161_letters_is_cut_with_a_sign},
            {"words_of_the_page_are_cleaned", t_words_of_the_page_are_cleaned},
            {"words_of_a_block_are_cleaned", t_words_of_a_block_are_cleaned},
            {"a_page_needs_an_address_and_a_person", t_a_page_needs_an_address_and_a_person},
            {"a_page_of_no_blocks_says_so", t_a_page_of_no_blocks_says_so},
            {"a_page_of_no_blocks_says_the_words_of_its_caller", t_a_page_of_no_blocks_says_the_words_of_its_caller},
            {"a_block_says_what_is_missing_in_it", t_a_block_says_what_is_missing_in_it},
            {"a_title_stands_above_its_block", t_a_title_stands_above_its_block}, {"a_folded_block_is_its_line", t_a_folded_block_is_its_line},
            {"a_quiet_block_with_nothing_is_named_in_the_last_line", t_a_quiet_block_with_nothing_is_named_in_the_last_line},
            {"a_state_is_said_in_the_block", t_a_state_is_said_in_the_block},
            {"a_closed_block_names_no_owner", t_a_closed_block_names_no_owner},
            {"a_denied_block_says_only_its_title_and_who_can_open_it", t_a_denied_block_says_only_its_title_and_who_can_open_it},
            {"a_denied_line_without_a_document_says_nothing_of_it", t_a_denied_line_without_a_document_says_nothing_of_it},
            {"a_closed_block_tells_nothing_but_the_area", t_a_closed_block_tells_nothing_but_the_area},
            {"a_closed_block_fits_longest_area_and_owner", t_a_closed_block_fits_longest_area_and_owner},
            {"only_paths_of_the_document_get_its_key", t_only_paths_of_the_document_get_its_key})

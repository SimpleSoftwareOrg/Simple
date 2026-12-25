#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

enum { LIMIT_TEXT = 8192, LIMIT_MENU = 40 };

static const char LIMIT_DIGITS[] = "0123456789";
static char g_limit_present[LIMIT_TEXT];
static char g_limit_compiled[LIMIT_TEXT];

static void limit_put_name(core_buf_t *text, uint32_t index) {
    core_buf_put_char(text, 'n');
    core_buf_put_char(text, LIMIT_DIGITS[index / 10]);
    core_buf_put_char(text, LIMIT_DIGITS[index % 10]);
}

static const char *limit_names(char *into, const char *head, uint32_t count) {
    core_buf_t text;
    (void)core_buf_init(&text, into, LIMIT_TEXT);
    core_buf_put_str(&text, core_str_from_cstr(head));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, ' ');
        limit_put_name(&text, index);
    }
    return core_buf_cstr(&text);
}

static const char *limit_lines(const char *head, const char *end, uint32_t count) {
    core_buf_t text;
    (void)core_buf_init(&text, g_limit_present, LIMIT_TEXT);
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, ';');
        core_buf_put_str(&text, core_str_from_cstr(head));
        limit_put_name(&text, index);
        core_buf_put_str(&text, core_str_from_cstr(end));
    }
    return core_buf_cstr(&text);
}

static uint16_t limit_reason(const char *present, const char *instruction) {
    return sheet_kit_apply(&(sheet_kit_try){.compiled = "a b c", .present = present, .instruction = instruction, .most = LIMIT_MENU});
}

static void t_40_closed_blocks_are_kept_and_41_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_reason(limit_names(g_limit_present, "closed ", 39), "close a"), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.closed_count, 40);
    CHECK_EQ_U64(test, limit_reason(limit_names(g_limit_present, "closed ", 40), "close a"), SCREENREASON_CLOSED);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page keeps at most 40 closed blocks. Add one of them again first.");
}

static void t_12_added_blocks_are_kept_and_13_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_reason(limit_names(g_limit_present, "added ", 11), "add x"), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.added_count, 12);
    CHECK_EQ_U64(test, limit_reason(limit_names(g_limit_present, "added ", 12), "add x"), SCREENREASON_ADDED);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page keeps at most 12 added blocks. Close one of them first.");
}

static void t_32_settings_are_kept_and_33_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_reason(limit_lines("set ", " rows 5", 31), "set a rows 5"), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.set_count, 32);
    CHECK_EQ_U64(test, limit_reason(limit_lines("set ", " rows 5", 32), "set a rows 5"), SCREENREASON_SETS);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page keeps at most 32 settings of your own. Set one of them to standard first.");
}

static void t_40_widths_are_kept_and_41_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_reason(limit_lines("size ", " half", 39), "size a half"), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.size_count, 40);
    CHECK_EQ_U64(test, limit_reason(limit_lines("size ", " half", 40), "size a half"), SCREENREASON_SIZES);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page keeps at most 40 widths of your own. Set one of them to standard first.");
}

static uint16_t limit_order(uint32_t count, uint16_t most, const char *present, const char *instruction) {
    const char *compiled = limit_names(g_limit_compiled, "", count);
    return sheet_kit_apply(&(sheet_kit_try){.compiled = compiled, .present = present, .instruction = instruction, .most = most});
}

static void t_an_order_holds_40_and_41_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_order(39, 40, "", "add a"), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.order_count, 40);
    CHECK_EQ_U64(test, limit_order(40, 40, "", "add a"), SCREENREASON_FULL);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page would have more than 40 blocks. Close one first.");
    CHECK_EQ_U64(test, limit_order(40, 100, "", "add a top ."), SCREENREASON_FULL);
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page would have more than 40 blocks. Close one first.");
}

static void t_a_page_holds_12_blocks_and_13_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_order(11, 12, "", "add a"), 0);
    CHECK_EQ_U64(test, limit_order(12, 12, "", "add a"), SCREENREASON_FULL);
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page would have more than 12 blocks. Close one first.");
    CHECK_EQ_U64(test, limit_order(12, 12, "closed n03", "add n03"), 0);
    CHECK_EQ_U64(test, limit_order(13, 12, "closed n03", "add n03"), SCREENREASON_FULL);
    CHECK_EQ_U64(test, limit_order(13, 12, "", "set n00 rows 5"), SCREENREASON_FULL);
    CHECK_EQ_U64(test, limit_order(13, 12, "", "close n00"), 0);
    CHECK_EQ_U64(test, limit_order(14, 12, "", "close n00"), 0);
    CHECK_EQ_U64(test, limit_order(40, 40, "added x", "set n00 rows 5"), SCREENREASON_FULL);
}

static void t_a_full_page_of_ones_own_is_said_to_be_full(ctest_t *test) {
    sheet_kit_try own = {.is_own_page = true, .present = limit_names(g_limit_present, "added ", 12), .instruction = "add x"};
    CHECK_EQ_U64(test, sheet_kit_apply(&own), SCREENREASON_FULL);
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This page would have more than 12 blocks. Close one first.");
    own.present = limit_names(g_limit_present, "added ", 11);
    CHECK_EQ_U64(test, sheet_kit_apply(&own), 0);
}

static void t_undo_gives_any_text_back_that_fits(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b", .present = "closed a", .instruction = "undo", .before = "no sheet at all", .sheet_max = 15};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "no sheet at all");
    how.sheet_max = 14;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SHEET);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
}

static uint16_t limit_bytes(size_t kept, size_t sheet_max) {
    memset(g_limit_present, 'x', kept);
    memcpy(g_limit_present, "later ", 6);
    g_limit_present[kept] = '\0';
    return sheet_kit_apply(&(sheet_kit_try){.compiled = "a b c", .present = g_limit_present, .instruction = "close a", .sheet_max = sheet_max});
}

static void t_a_sheet_of_1024_bytes_is_kept_and_1025_refused(ctest_t *test) {
    CHECK_EQ_U64(test, limit_bytes(1015, 1024), 0);
    CHECK_EQ_U64(test, strlen(sheet_kit_text()), 1024);
    CHECK_EQ_U64(test, limit_bytes(1016, 1024), SCREENREASON_SHEET);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This arrangement is too long to keep. Send \"standard\" to begin again.");
    CHECK_EQ_U64(test, limit_bytes(1016, 1025), 0);
}

static void t_the_setting_goes_up_to_4096_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, limit_bytes(4087, 4096), 0);
    CHECK_EQ_U64(test, strlen(sheet_kit_text()), 4096);
    CHECK_EQ_U64(test, limit_bytes(4088, 4096), SCREENREASON_SHEET);
    CHECK_EQ_U64(test, limit_bytes(4088, 8000), SCREENREASON_SHEET);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
}

static void t_lines_of_a_newer_version_stay_and_more_than_fit_stop_a_change(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b", .present = "glow a", .instruction = "close b", .kept_room = 7};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "closed b\nglow a");
    how.kept_room = 6;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_NEWER);
    how.instruction = "standard";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    how.instruction = "undo";
    how.before = "glow b";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "glow b");
}

static void limit_only_ways_back(ctest_t *test, sheet_kit_try how) {
    static const char *const changes[] = {"close a", "add x", "set a rows 5", "size a half", "move a top .", "set . order standard", "set b rows standard"};
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        how.instruction = changes[index];
        CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_NEWER);
        CHECK_EQ_STR(test, sheet_kit_text(), "");
    }
    how.instruction = "undo";
    how.before = "closed b";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "closed b");
    how.instruction = "standard";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), how.is_own_page ? SCREENREASON_EMPTY : 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
}

static void t_a_sheet_that_cannot_be_read_is_never_taken_for_empty(ctest_t *test) {
    static const char *const bad[] = {"order b a;size b quarter", "order b  a", "order b a;closed a", "closed b;closed c", "later b;;closed b"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        limit_only_ways_back(test, (sheet_kit_try){.compiled = "a b", .present = bad[index]});
        limit_only_ways_back(test, (sheet_kit_try){.is_own_page = true, .present = bad[index]});
    }
}

static void t_a_sheet_over_the_byte_limit_is_never_taken_for_empty(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b", .present = "order b a;later xxxxx", .instruction = "size a half", .sheet_max = 33};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    how.sheet_max = 20;
    limit_only_ways_back(test, how);
}

CTEST_SUITE("screensheet_limits",
    { "40_closed_blocks_are_kept_and_41_refused", t_40_closed_blocks_are_kept_and_41_refused },
    { "12_added_blocks_are_kept_and_13_refused", t_12_added_blocks_are_kept_and_13_refused },
    { "32_settings_are_kept_and_33_refused", t_32_settings_are_kept_and_33_refused },
    { "40_widths_are_kept_and_41_refused", t_40_widths_are_kept_and_41_refused },
    { "an_order_holds_40_and_41_is_refused", t_an_order_holds_40_and_41_is_refused },
    { "a_page_holds_12_blocks_and_13_is_refused", t_a_page_holds_12_blocks_and_13_is_refused },
    { "a_full_page_of_ones_own_is_said_to_be_full", t_a_full_page_of_ones_own_is_said_to_be_full },
    { "undo_gives_any_text_back_that_fits", t_undo_gives_any_text_back_that_fits },
    { "a_sheet_of_1024_bytes_is_kept_and_1025_refused", t_a_sheet_of_1024_bytes_is_kept_and_1025_refused },
    { "the_setting_goes_up_to_4096_bytes", t_the_setting_goes_up_to_4096_bytes },
    { "lines_of_a_newer_version_stay_and_more_than_fit_stop_a_change", t_lines_of_a_newer_version_stay_and_more_than_fit_stop_a_change },
    { "a_sheet_that_cannot_be_read_is_never_taken_for_empty", t_a_sheet_that_cannot_be_read_is_never_taken_for_empty },
    { "a_sheet_over_the_byte_limit_is_never_taken_for_empty", t_a_sheet_over_the_byte_limit_is_never_taken_for_empty })

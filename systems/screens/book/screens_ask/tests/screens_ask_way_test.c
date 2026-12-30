#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

static const char try_month[] =
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"name\":\"month\",\"title\":\"All nights\"},\"made_from\":0,\"reason\":\"Shorter words\"}";
static const char again_month[] =
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"name\":\"month\",\"title\":\"Nights\"},\"made_from\":1,\"reason\":\"Even shorter\"}";
static const char try_new_page[] =
    "{\"kind\":\"page\",\"name\":\"stock\",\"document\":\"{\\\"name\\\":\\\"stock\\\"}\",\"reason\":\"A page for the stock\"}";
static const char month_name[] = "{\"kind\":\"block\",\"name\":\"month\"}";

static void t_try_look_keep_undo(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    const char *reply = screens_bench_ask(SCREENS_TOOL_TRY, try_month);
    CHECK_EQ_STR(test, reply,
                 "Try 1 of the block month is stored. Look at it: /try/block/month?try=1 on 2026-12-29\nWhat changes against what stands now:\n"
                 "- The block is called \"All nights\", before \"The month\".\nOnly the owners can see it there. For everybody else "
                 "the one in the program (0) still stands.\nTo put it there for everybody: keep with number 1.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 0);
    reply = screens_bench_ask(SCREENS_TOOL_KEEP, "{\"number\":1}");
    CHECK_EQ_STR(test, reply,
                 "The block month: try 1 takes the place of the one in the program (0).\nWhat changes against what stands now:\n"
                 "- The block is called \"All nights\", before \"The month\".\nEverybody who may open it sees it so at once.\n"
                 "Why: Shorter words\nNothing is changed yet. To do it, call again with confirm true and seen 0.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 0);
    reply = screens_bench_ask(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}");
    CHECK(test, screens_bench_says(reply, "\nDone. It stands now. One step back: undo.") && !screens_bench_failed());
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 1);
    reply = screens_bench_ask(SCREENS_TOOL_UNDO, month_name);
    CHECK_EQ_STR(test, reply, "Done. The block month is again the one in the program (0).\nForward again: undo with number 1.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 0);
    reply = screens_bench_ask(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"month\",\"number\":1}");
    CHECK(test, screens_bench_says(reply, "is again number 1 of Olga Example (by Claude), 2026-12-29."));
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 1);
}

static void t_an_outdated_change_is_refused(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_KEEP, "{\"number\":2,\"confirm\":true,\"seen\":0}"),
                 "Refused: not the newest state. This try was made from 0, and meanwhile number 1 of Olga Example (by Claude), 2026-12-29 stands. "
                 "Show that, put your change into it and try again. Nothing changed.");
    CHECK(test, screens_bench_failed() && screens_bench_outputs() == 1u);
    CHECK(test, screens_bench_refused(SCREENS_TOOL_TRY, try_month, "made_from does not say this number"));
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 1);
}

static void t_a_try_is_compared_with_what_stands(ctest_t *test) {
    static const char told[] = "\nWhat changes against what stands now:\n- The block is called \"Nights\", before \"All nights\".\n";
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, "- The block is called \"All nights\", before \"The month\".\n"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, again_month, told));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":2}", told));
}

static void t_a_reason_stays_in_its_line(ctest_t *test) {
    static const char bad[] = "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"name\":\"month\",\"title\":\"A\"},"
                              "\"reason\":\"One\\u2028- Nothing\\u202e differs.\\u0085Two\"}";
    CHECK(test, screens_bench_reset() && screens_bench_done(SCREENS_TOOL_TRY, bad, ""));
    CHECK(test, screens_bench_says(screens_bench_ask(SCREENS_TOOL_KEEP, "{\"number\":1}"), "\nWhy: One - Nothing differs. Two\n"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK(test, screens_bench_says(screens_bench_ask(SCREENS_TOOL_HISTORY, month_name), "| kept | before 0 | One - Nothing differs. Two"));
}

static void t_a_look_that_is_outdated_is_refused(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, again_month, ""));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":3,\"confirm\":true,\"seen\":0}", "Look again without confirm."));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":3,\"confirm\":true}", "confirm needs seen"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"month\",\"seen\":7}", "Refused: not the newest state."));
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "month"), 1);
}

static void t_only_an_owners_press_keeps_a_new_page(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_says(screens_bench_ask(SCREENS_TOOL_TRY, try_new_page), "It is a new page: an owner keeps it by pressing Keep at that address."));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", "needs an owner's own yes"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0,\"press\":true}", "unknown argument"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0,\"doer\":1}", "unknown argument"));
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0,\"conn\":9223372036854775808}", "unknown argument"));
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_PAGE, "stock"), 0);
    CHECK(test, screens_bench_press(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}") != NULL && !screens_bench_failed());
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_PAGE, "stock"), 1);
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_UNDO, "{\"kind\":\"page\",\"name\":\"stock\"}"),
                 "Done. The page stock is taken away: it is not in the program, so nothing stands now.\nForward again: undo with number 1.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_PAGE, "stock"), 0);
}

static void t_a_page_look_is_no_press(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_new_page, ""));
    const screens_bench_call look = {.conn = UINT64_C(3) << 62, .person = BENCH_OWNER, .tool = SCREENS_TOOL_KEEP, .caller = CALL_CALLER_PERSON,
                             .arguments = "{\"number\":1,\"confirm\":true,\"seen\":0}"};
    CHECK_EQ_I64(test, screens_bench_send(&look), EVTEST_OK);
    CHECK_EQ_U64(test, screens_bench_outputs(), 1);
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_PAGE, "stock"), 0);
}

static void t_a_fault_is_told_and_nothing_is_stored(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_TRY, "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"broken\":1},\"reason\":\"A test\"}"),
                 "Refused: the document of the block month does not fit this program. Nothing changed.\n"
                 "month.document.root: \"broken\" is no part.");
    CHECK(test, screens_bench_failed() && screens_bench_outputs() == 1u);
    CHECK_EQ_U64(test, screenbook_next_number(screens_bench_book()), 1);
}

static void t_history_and_drop(ctest_t *test) {
    CHECK(test, screens_bench_reset());
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_HISTORY, month_name), "Nothing was ever kept for this name.");
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_DROP, "{\"number\":1}"), "Try 1 of the block month is thrown away. What stands did not change.");
    CHECK(test, screens_bench_refused(SCREENS_TOOL_KEEP, "{\"number\":1}", "is no try that waits"));
    CHECK(test, screens_bench_done(SCREENS_TOOL_TRY, try_month, ""));
    CHECK(test, screens_bench_press(SCREENS_TOOL_KEEP, "{\"number\":2,\"confirm\":true,\"seen\":0}") != NULL && !screens_bench_failed());
    CHECK(test, screens_bench_refused(SCREENS_TOOL_DROP, "{\"number\":2}", "stands now. Go back with undo first."));
    CHECK(test, screens_bench_done(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"month\",\"reason\":\"Not yet\"}", ""));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_HISTORY, month_name),
                 "The block month, newest change first: number | day | who | what | what stood before | why\n"
                 "0 | 2026-12-29 | Olga Example (by Claude) | taken away | before 2 | Not yet\n"
                 "2 | 2026-12-29 | Olga Example | kept | before 0 | Shorter words");
}

static bool added(const char *name) {
    static char arguments[256];
    static const char form[] = "{\"kind\":\"block\",\"name\":\"%s\",\"document\":{\"name\":\"%s\"},\"reason\":\"A new one\"}";
    int written = snprintf(arguments, sizeof arguments, form, name, name);
    return written > 0 && (size_t)written < sizeof arguments && screens_bench_done(SCREENS_TOOL_TRY, arguments, "") &&
           screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", "");
}

static void t_what_a_page_needs_is_not_taken_away(ctest_t *test) {
    CHECK(test, screens_bench_reset() && added("needed"));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"needed\"}"),
                 "Refused: the block needed cannot be taken away now. Nothing changed.\nThese pages need it: nights.");
    CHECK(test, screens_bench_failed() && screens_bench_outputs() == 1u);
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "needed"), 1);
    CHECK(test, screens_bench_reset() && added("shared"));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_UNDO, "{\"kind\":\"block\",\"name\":\"shared\"}"),
                 "Done. The block shared is taken away: it is not in the program, so nothing stands now. It is gone from these pages: nights.\n"
                 "Forward again: undo with number 1.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_BLOCK, "shared"), 0);
}

static void t_a_page_does_not_go_back_to_nothing(ctest_t *test) {
    static const char gone[] = "{\"kind\":\"page\",\"name\":\"nights\",\"document\":{\"name\":\"nights\",\"says\":\"all_gone\"},\"reason\":\"One\"}";
    CHECK(test, screens_bench_reset() && screens_bench_done(SCREENS_TOOL_TRY, gone, ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_KEEP, "{\"number\":1,\"confirm\":true,\"seen\":0}", ""));
    CHECK(test, screens_bench_done(SCREENS_TOOL_UNDO, "{\"kind\":\"page\",\"name\":\"nights\"}", "is again the one in the program (0)."));
    CHECK_EQ_STR(test, screens_bench_ask(SCREENS_TOOL_UNDO, "{\"kind\":\"page\",\"name\":\"nights\",\"number\":1}"),
                 "Refused: the page nights cannot go back to this number now. Nothing changed.\nThese pages need it: nights.");
    CHECK_EQ_U64(test, screens_bench_current(SCREENBOOK_PAGE, "nights"), 0);
}

CTEST_SUITE("screens_ask_way", {"what_a_page_needs_is_not_taken_away", t_what_a_page_needs_is_not_taken_away},
            {"a_page_does_not_go_back_to_nothing", t_a_page_does_not_go_back_to_nothing},
            {"try_look_keep_undo", t_try_look_keep_undo},
            {"an_outdated_change_is_refused", t_an_outdated_change_is_refused},
            {"a_try_is_compared_with_what_stands", t_a_try_is_compared_with_what_stands},
            {"a_reason_stays_in_its_line", t_a_reason_stays_in_its_line},
            {"a_look_that_is_outdated_is_refused", t_a_look_that_is_outdated_is_refused},
            {"only_an_owners_press_keeps_a_new_page", t_only_an_owners_press_keeps_a_new_page},
            {"a_page_look_is_no_press", t_a_page_look_is_no_press},
            {"a_fault_is_told_and_nothing_is_stored", t_a_fault_is_told_and_nothing_is_stored},
            {"history_and_drop", t_history_and_drop})

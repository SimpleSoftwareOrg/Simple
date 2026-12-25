#include "ctest/ctest.h"
#include "lib/view/shell/session_expected.h"
#include "lib/view/shell/tests/shell_kit.h"

static void t_a_session_is_pinned_byte_for_byte(ctest_t *test) {
    static const char *const changes[] = {"close cost",    "screen copy",  "screen name", "screen new",    "screen open 3",
                                          "screen close", "undo", "screen open 1", "undo"};
    core_str_t left = core_str_from_cstr((const char *)session_expected);
    (void)shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    for (size_t index = 0; index < sizeof changes / sizeof *changes; index++) {
        core_str_t sent;
        CHECK_EQ_I64(test, index == 2 ? shell_kit_name("Night") : shell_kit_change(changes[index]), SHELL_DONE);
        CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
        sent = core_str_from_cstr(shell_kit_sent());
        if (!core_str_starts_with(left, sent)) {
            CHECK_EQ_STR(test, sent.ptr, left.ptr);
            return;
        }
        left.ptr += sent.len;
        left.len -= sent.len;
    }
    CHECK_EQ_U64(test, left.len, 0);
}

static void t_a_new_count_sends_one_entry(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_sent(), "");
    kit->entries[1].count = 4;
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_sent(),
                 "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"wall\",\"components\":[{\"id\":\"ShellTo_money\",\"component\":\"NavItem\","
                 "\"@catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\",\"label\":\"Money\",\"icon\":\"payment\",\"route\":\"\",\"badge\":\"4\","
                 "\"@accessibility\":{\"label\":\"Money, 4\"},\"action\":{\"event\":{\"name\":\"shell.entry\",\"context\":{\"name\":\"money\"}}}}]}}\n");
}

CTEST_SUITE("shell_session",
            {"a_session_is_pinned_byte_for_byte", t_a_session_is_pinned_byte_for_byte},
            {"a_new_count_sends_one_entry", t_a_new_count_sends_one_entry})

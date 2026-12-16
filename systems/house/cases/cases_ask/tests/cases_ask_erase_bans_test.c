#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

enum { ARGS_ROOM = 256, WANT_ROOM = 512, CASE_A = 1, CASE_B = 2, GUEST = 5, OTHER = 6, TONIGHT = 20798 };

static const int64_t last_second_us = 1797069599000000;
static const int64_t next_noon_us = 1797069600000000;
static cases_keep_state keep;
static cases_file_state file;
static char args[ARGS_ROOM];
static char want[WANT_ROOM];
static const char typed_stays[] = "Texts that people typed, such as entries, actions and descriptions, stay and may still mention this person. ";
static const char case_gone[] = " and this cannot be undone; the record stays in the event log and its backups, and copies of its files stay in "
                                "the backups.";
static const char profile_gone[] = ", but texts that people typed, such as entries, actions and descriptions, stay and may still mention this "
                                   "person. This cannot be undone; the record stays in the event log and its backups.";

static void ban(uint32_t case_id, uint32_t profile, int32_t from, int32_t until) {
    file_kit_ban made = {.case_id = case_id, .profile = profile, .from = from, .until = until, .outcome = CASES_OUTCOME_BANNED,
                         .scope = CASES_BAN_ALL};
    file_kit_role(&file, case_id, profile, CASES_ROLE_SUBJECT);
    file_kit_outcome(&file, &made);
}

static void set_up(void) {
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&keep, CASE_A, "Case", "");
    cases_kit_open(&keep, CASE_B, "Case", "");
    file_kit_alias(&file, GUEST, "guest-a");
    file_kit_alias(&file, OTHER, "guest-b");
}

static bool ready(void) {
    return ask_bench_reset() && ask_bench_preset(&keep) && ask_bench_preset_file(&file);
}

static bool of_profile(const char *kind) {
    return strcmp(kind, "profile") == 0;
}

static bool asks_first(const char *kind, uint32_t target, const char *bans) {
    (void)snprintf(args, sizeof args, "{\"%s\":%u,\"reason\":\"a mistake\"}", kind, (unsigned)target);
    (void)snprintf(want, sizeof want,
                   "Nothing is erased yet. Bans that are active or still to come and would end with it: %s. Uploaded files that would "
                   "go with it: 0. %sTell the owner this and "
                   "ask first; after a clear yes, call again with confirm: erase %s %u; it cannot be undone.\n",
                   bans, of_profile(kind) ? typed_stays : "", kind, (unsigned)target);
    return ask_bench_refused_is(CASES_TOOL_ERASE, ASK_BENCH_OWNER, args, want) && ask_bench_count_of(CASES_ERASED) == 0u;
}

static bool erased_says(const char *kind, uint32_t target, uint32_t bans) {
    (void)snprintf(args, sizeof args, "{\"%s\":%u,\"reason\":\"a mistake\",\"confirm\":\"erase %s %u\"}", kind, (unsigned)target, kind,
                   (unsigned)target);
    (void)snprintf(want, sizeof want,
                   "Erased %s %u. Bans that ended with it: %u. Uploaded files that went with it: 0. No tool shows it any more%s\n",
                   kind, (unsigned)target, (unsigned)bans, of_profile(kind) ? profile_gone : case_gone);
    return ask_bench_answer_is(CASES_TOOL_ERASE, ASK_BENCH_OWNER, args, want) && ask_bench_count_of(CASES_ERASED) == 1u;
}

static void t_without_a_ban_both_texts_say_none(ctest_t *test) {
    set_up();
    CHECK(test, ready());
    CHECK(test, asks_first("case", CASE_A, "none"));
    CHECK(test, asks_first("profile", GUEST, "none"));
    CHECK(test, erased_says("case", CASE_A, 0));
    CHECK(test, erased_says("profile", GUEST, 0));
}

static void t_an_active_ban_is_counted_with_its_last_night(ctest_t *test) {
    set_up();
    ban(CASE_A, GUEST, TONIGHT - 1, TONIGHT + 1);
    CHECK(test, ready());
    CHECK(test, asks_first("case", CASE_A, "1, the last until the night of 2026-12-12, included"));
    CHECK(test, asks_first("case", CASE_B, "none"));
    CHECK(test, asks_first("profile", OTHER, "none"));
    CHECK(test, erased_says("case", CASE_A, 1));
}

static void t_a_ban_still_to_come_is_counted(ctest_t *test) {
    set_up();
    ban(CASE_A, GUEST, TONIGHT + 1, TONIGHT + 2);
    CHECK(test, ready());
    CHECK(test, asks_first("case", CASE_A, "1, the last until the night of 2026-12-13, included"));
    CHECK(test, erased_says("profile", GUEST, 1));
}

static void t_a_ban_is_over_at_the_noon_after_its_last_night(ctest_t *test) {
    set_up();
    ban(CASE_A, GUEST, TONIGHT - 1, TONIGHT);
    CHECK(test, ready());
    ask_bench_at(last_second_us);
    CHECK(test, asks_first("case", CASE_A, "1, the last until the night of 2026-12-11, included"));
    ask_bench_at(next_noon_us);
    CHECK(test, asks_first("case", CASE_A, "none"));
    CHECK(test, asks_first("profile", GUEST, "none"));
    CHECK(test, erased_says("case", CASE_A, 0));
}

static void t_a_profile_counts_its_bans_in_every_kept_case(ctest_t *test) {
    set_up();
    ban(CASE_A, GUEST, TONIGHT, TONIGHT + 3);
    ban(CASE_B, GUEST, TONIGHT + 1, TONIGHT + 2);
    ban(CASE_B, OTHER, TONIGHT, TONIGHT + 9);
    CHECK(test, ready());
    CHECK(test, asks_first("profile", GUEST, "2, the last until the night of 2026-12-14, included"));
    CHECK(test, asks_first("case", CASE_B, "2, the last until the night of 2026-12-20, included"));
    CHECK(test, erased_says("case", CASE_A, 1));
    CHECK_EQ_I64(test, ask_bench_fold_outputs(), EVTEST_OK);
    CHECK(test, asks_first("profile", GUEST, "1, the last until the night of 2026-12-13, included"));
    CHECK(test, erased_says("profile", GUEST, 1));
}

CTEST_SUITE("cases_ask_erase_bans", {"without_a_ban_both_texts_say_none", t_without_a_ban_both_texts_say_none},
            {"an_active_ban_is_counted_with_its_last_night", t_an_active_ban_is_counted_with_its_last_night},
            {"a_ban_still_to_come_is_counted", t_a_ban_still_to_come_is_counted},
            {"a_ban_is_over_at_the_noon_after_its_last_night", t_a_ban_is_over_at_the_noon_after_its_last_night},
            {"a_profile_counts_its_bans_in_every_kept_case", t_a_profile_counts_its_bans_in_every_kept_case})

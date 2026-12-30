#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/house/cases/cases_due/cases_due.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/foreign/house_foreign.h"

enum { AREA_BYTES = 2097152, JOURNAL_BYTES = 1048576, AT_S = 1797000000, HOST_S = 79360, TODAY = 20798, WAKE_S = 26460 };

enum { NIGHT_FRI = 20798, NIGHT_MARCH = 20904, NIGHT_OCTOBER = 21121 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static cases_keep_state keep;
static cases_file_state file;
static cases_due_state due;
static cases_keep_state keep_given;
static cases_file_state file_given;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &cases_keep_module, .state = &keep, .state_bytes = sizeof keep},
    {.module = &cases_file_module, .state = &file, .state_bytes = sizeof file},
    {.module = &cases_due_module, .state = &due, .state_bytes = sizeof due},
};

static const ev_subsystem subsystem = {.name = "cases", .catalog = &cases_catalog, .instances = instances, .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {CASES_CLOCK_TICK, &clock_tick_entry},
};

static bool open_kit(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .module = "cases.due",
                            .area = area, .area_bytes = sizeof area, .system_number = 6};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs, .input_count = 1};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void given_reset(void) {
    memset(&keep_given, 0, sizeof keep_given);
    memset(&file_given, 0, sizeof file_given);
    cases_kit_open(&keep_given, 7, "Fight", NULL);
    cases_kit_open(&keep_given, 8, "Theft", NULL);
    file_kit_alias(&file_given, 41, "guest-a");
    file_kit_alias(&file_given, 42, "guest-b");
}

typedef struct due_edge {
    uint32_t at_s;
    int32_t day;
    int32_t night;
    uint32_t wake_s;
} due_edge;

static const due_edge edges[] = {
    {1797026340, NIGHT_FRI, NIGHT_FRI, 120},
    {1797026460, NIGHT_FRI + 1, NIGHT_FRI, 43200},
    {1797069599, NIGHT_FRI + 1, NIGHT_FRI, 61},
    {1797069600, NIGHT_FRI + 1, NIGHT_FRI + 1, 43260},
    {1806184860, NIGHT_MARCH + 1, NIGHT_MARCH, 39600},
    {1806224399, NIGHT_MARCH + 1, NIGHT_MARCH, 61},
    {1806224400, NIGHT_MARCH + 1, NIGHT_MARCH + 1, 43260},
    {1824930060, NIGHT_OCTOBER + 1, NIGHT_OCTOBER, 46800},
    {1824976799, NIGHT_OCTOBER + 1, NIGHT_OCTOBER, 61},
    {1824976800, NIGHT_OCTOBER + 1, NIGHT_OCTOBER + 1, 43260},
};

typedef struct due_night {
    uint32_t noon_s;
    uint32_t after_midnight_s;
    uint32_t next_noon_s;
    int32_t night;
} due_night;

static const due_night due_nights[] = {
    {1796983260, 1797026460, 1797069660, NIGHT_FRI},
    {1806141660, 1806184860, 1806224460, NIGHT_MARCH},
    {1824886860, 1824930060, 1824976860, NIGHT_OCTOBER},
};

static clock_tick tick = {.at_s = HOST_S, .asked_s = HOST_S};
static const evtest_event tick_event = {.kind = CASES_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                                   .time_us = (int64_t)AT_S * 1000000, .stored = true};

static bool tick_after(cases_due_dates last, const evtest_event *event) {
    cases_due_book book = {.last_day = last.day, .last_night = last.night};
    if (!open_kit()) return false;
    if (evtest_kit_preset(&kit, "cases.book", &keep_given.book, sizeof keep_given.book) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "cases.people", &file_given.people, sizeof file_given.people) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "cases.actions", &file_given.actions, sizeof file_given.actions) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "cases.due", &book, sizeof book) != EVTEST_OK) return false;
    return evtest_kit_deliver(&kit, event) == EVTEST_OK;
}

static bool tick_at(int32_t last_day, const evtest_event *event) {
    return tick_after((cases_due_dates){.day = last_day, .night = last_day}, event);
}

static bool tick_on(uint32_t at_s, int32_t last_day, int32_t last_night) {
    evtest_event event = tick_event;
    event.time_us = (int64_t)at_s * 1000000;
    return tick_after((cases_due_dates){.day = last_day, .night = last_night}, &event);
}

static bool tick_with(int32_t last_day) {
    return tick_at(last_day, &tick_event);
}

static bool raised_on(uint32_t index, uint16_t kind, const char *title, int32_t date) {
    ev_head head;
    const unsigned char *payload = NULL;
    notify_raise event;
    int32_t subject_day = 0;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != HOUSE_FOREIGN_NOTIFY_RAISE) return false;
    memcpy(&event, payload, sizeof event);
    memcpy(&subject_day, event.subject, sizeof subject_day);
    if (event.kind != kind || event.night != date || subject_day != date || event.amount_cents != 0) return false;
    return head.len == sizeof event + strlen(title) && memcmp(payload + sizeof event, title, strlen(title)) == 0;
}

static bool raised(uint32_t index, uint16_t kind, const char *title) {
    return raised_on(index, kind, title, TODAY);
}

static bool woken_after(uint32_t index, uint32_t after_s) {
    ev_head head;
    const unsigned char *payload = NULL;
    clock_wake wake;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != CASES_CLOCK_WAKE) return false;
    memcpy(&wake, payload, sizeof wake);
    return wake.after_s == after_s && wake.from_s == HOST_S;
}

static bool woken(uint32_t index) {
    return woken_after(index, WAKE_S);
}

static void t_the_dates_and_the_wake_follow_midnight_and_noon(ctest_t *test) {
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) {
        cases_due_dates dates = cases_due_dates_at(edges[index].at_s);
        CHECK_EQ_I64(test, dates.day, edges[index].day);
        CHECK_EQ_I64(test, dates.night, edges[index].night);
        CHECK_EQ_U64(test, cases_due_wake_s(edges[index].at_s), edges[index].wake_s);
    }
    CHECK_EQ_U64(test, cases_due_wake_s(AT_S), WAKE_S);
    CHECK_EQ_U64(test, cases_due_module.state_bytes, 16);
    CHECK_EQ_STR(test, cases_due_module.selectors[0].name, "cases.due");
}

static void given_one_night(int32_t night) {
    file_kit_ban ban = {.case_id = 7, .profile = 41, .from = night, .until = night, .outcome = CASES_OUTCOME_BANNED, .scope = 1};
    given_reset();
    file_kit_due(&file_given, 7, 1, night + 1);
    file_kit_outcome(&file_given, &ban);
}

static void check_one_night(ctest_t *test, const due_night *given) {
    int32_t night = given->night;
    given_one_night(night);
    CHECK(test, tick_on(given->noon_s, night, night - 1));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, raised_on(0, NOTIFY_KIND_BAN_STARTS, "A door ban starts", night));
    CHECK(test, tick_on(given->after_midnight_s, night, night));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, raised_on(0, NOTIFY_KIND_CASE_DUE, "A case action is due", night + 1));
    CHECK(test, tick_on(given->next_noon_s, night + 1, night));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, raised_on(0, NOTIFY_KIND_BAN_ENDED, "A door ban has ended", night + 1));
}

static void t_bans_change_at_noon_and_actions_fall_due_at_midnight(ctest_t *test) {
    for (size_t index = 0; index < sizeof due_nights / sizeof due_nights[0]; index++) check_one_night(test, &due_nights[index]);
}

static cases_due_counts counted(int32_t back) {
    cases_due_world world = {.book = &keep_given.book, .people = &file_given.people, .actions = &file_given.actions};
    cases_due_dates from = {.day = TODAY - back, .night = TODAY - back};
    return cases_due_count(&world, from, (cases_due_dates){.day = TODAY, .night = TODAY});
}

static void t_counts_take_open_actions_and_ban_edges_of_kept_cases(ctest_t *test) {
    file_kit_ban ban = {.case_id = 7, .profile = 41, .from = TODAY, .until = TODAY + 5, .outcome = CASES_OUTCOME_BANNED, .scope = 1};
    cases_due_counts counts;
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    file_kit_due(&file_given, 7, 2, TODAY - 1);
    file_kit_due(&file_given, 8, 1, TODAY);
    file_kit_done(&file_given, 8, 1, "Done");
    file_kit_due(&file_given, 9, 1, TODAY);
    file_kit_outcome(&file_given, &ban);
    ban = (file_kit_ban){.case_id = 8, .profile = 42, .from = TODAY - 9, .until = TODAY - 1, .outcome = CASES_OUTCOME_BANNED, .scope = 1};
    file_kit_outcome(&file_given, &ban);
    counts = counted(1);
    CHECK_EQ_U64(test, counts.due, 1);
    CHECK_EQ_U64(test, counts.starts, 1);
    CHECK_EQ_U64(test, counts.ends, 1);
    counts = counted(2);
    CHECK_EQ_U64(test, counts.due, 2);
    file_kit_erase_profile(&file_given, 42);
    cases_kit_erase(&keep_given, 7);
    counts = counted(2);
    CHECK(test, counts.due == 0u && counts.starts == 0u && counts.ends == 0u);
}

static void t_a_first_tick_raises_what_falls_due_today_and_wakes_at_midnight(ctest_t *test) {
    file_kit_ban ban = {.case_id = 8, .profile = 42, .from = TODAY, .until = TODAY + 2, .outcome = CASES_OUTCOME_BANNED, .scope = 1};
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    file_kit_outcome(&file_given, &ban);
    CHECK(test, tick_with(0));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 3);
    CHECK(test, raised(0, NOTIFY_KIND_CASE_DUE, "A case action is due"));
    CHECK(test, raised(1, NOTIFY_KIND_BAN_STARTS, "A door ban starts"));
    CHECK(test, woken(2));
}

static void t_a_tick_after_missed_days_raises_a_ban_that_ended_meanwhile(ctest_t *test) {
    file_kit_ban ban = {.case_id = 8, .profile = 42, .from = TODAY - 9, .until = TODAY - 2, .outcome = CASES_OUTCOME_BANNED, .scope = 1};
    given_reset();
    file_kit_outcome(&file_given, &ban);
    CHECK(test, tick_with(TODAY - 3));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, raised(0, NOTIFY_KIND_BAN_ENDED, "A door ban has ended"));
    CHECK(test, woken(1));
    CHECK(test, tick_with(TODAY - 1));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, woken(0));
}

static void t_a_second_tick_on_the_same_day_only_wakes(ctest_t *test) {
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    CHECK(test, tick_with(TODAY));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, woken(0));
}

static void t_a_tick_of_unknown_time_raises_nothing_and_asks_again_in_a_minute(ctest_t *test) {
    static const evtest_event unknown = {.kind = CASES_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = INT64_MIN, .stored = true};
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    CHECK(test, tick_at(0, &unknown));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, woken_after(0, 60));
}

static void t_the_book_folds_the_tick_day_and_its_own_raises(ctest_t *test) {
    const cases_due_book *book = NULL;
    uint32_t bytes = 0;
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    CHECK(test, tick_with(0));
    CHECK(test, evtest_kit_fold_delivery(&kit, &tick_event) == EVTEST_OK);
    book = evtest_state(&kit.bench, "cases.due", &bytes);
    CHECK(test, book != NULL && bytes == sizeof *book);
    if (book == NULL) return;
    CHECK_EQ_I64(test, book->last_day, TODAY);
    CHECK_EQ_I64(test, book->last_night, TODAY);
    CHECK_EQ_U64(test, book->ticks, 1);
    CHECK_EQ_U64(test, book->raised, 1);
}

static void t_a_tick_past_u32_seconds_raises_nothing_and_wakes_in_a_minute(ctest_t *test) {
    static const evtest_event far_future = {.kind = CASES_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                                            .time_us = ((int64_t)UINT32_MAX + 100) * 1000000, .stored = true};
    given_reset();
    file_kit_due(&file_given, 7, 1, TODAY);
    CHECK(test, tick_at(0, &far_future));
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, woken_after(0, 60));
}

CTEST_SUITE("cases_due", {"the_dates_and_the_wake_follow_midnight_and_noon", t_the_dates_and_the_wake_follow_midnight_and_noon},
            {"bans_change_at_noon_and_actions_fall_due_at_midnight", t_bans_change_at_noon_and_actions_fall_due_at_midnight},
            {"counts_take_open_actions_and_ban_edges_of_kept_cases", t_counts_take_open_actions_and_ban_edges_of_kept_cases},
            {"a_first_tick_raises_what_falls_due_today_and_wakes_at_midnight",
             t_a_first_tick_raises_what_falls_due_today_and_wakes_at_midnight},
            {"a_tick_after_missed_days_raises_a_ban_that_ended_meanwhile", t_a_tick_after_missed_days_raises_a_ban_that_ended_meanwhile},
            {"a_second_tick_on_the_same_day_only_wakes", t_a_second_tick_on_the_same_day_only_wakes},
            {"a_tick_of_unknown_time_raises_nothing_and_asks_again_in_a_minute",
             t_a_tick_of_unknown_time_raises_nothing_and_asks_again_in_a_minute},
            {"a_tick_past_u32_seconds_raises_nothing_and_wakes_in_a_minute",
             t_a_tick_past_u32_seconds_raises_nothing_and_wakes_in_a_minute},
            {"the_book_folds_the_tick_day_and_its_own_raises", t_the_book_folds_the_tick_day_and_its_own_raises})

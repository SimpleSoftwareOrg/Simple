#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ROOM = 1024, EVENTS_A_NIGHT = 2, SHIFTS_AN_EVENT = 8, PAGES_MOST = 2000, FEW_NIGHTS = 3, TWINS = 6 };

static contracts_finding whole[ROOM];
static contracts_finding joined[ROOM];

static bool night_of(int night, unsigned first_event, uint32_t person) {
    char date[] = "2026-11-00";
    date[8] = (char)('0' + (night + 1) / 10);
    date[9] = (char)('0' + (night + 1) % 10);
    for (unsigned event = 0; event < EVENTS_A_NIGHT; event++) {
        for (unsigned shift = 0; shift < SHIFTS_AN_EVENT; shift++) {
            bench_shift_spec spec = {first_event + event, date, 22, 0, 480, BENCH_BAR, person, false};
            if (!bench_shift(&spec)) return false;
        }
    }
    return true;
}

static bool crowded(int nights) {
    staff_contract contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    contract.medical_day = 0;
    if (!bench_scene() || !contracts_bench_put(&contract)) return false;
    for (int night = 0; night < nights; night++) {
        if (!night_of(night, 1u + 2u * (unsigned)night, night % 2 == 0 ? BENCH_BEN : BENCH_CAI)) return false;
    }
    return true;
}

static bool twin_events(void) {
    for (uint8_t event = 1; event <= TWINS; event++) {
        staff_shift_row row = {.position = BENCH_DOOR, .slot = 1, .person = BENCH_BEN, .flags = STAFF_ROW_ADDED, .pay_cents = STAFF_PAY_NONE};
        staff_frozen frozen = {.start_utc = contracts_bench_at("2026-11-02", 22, 0), .end_utc = contracts_bench_at("2026-11-02", 23, 0)};
        contracts_bench_event_id(row.event, 9999);
        row.event[14] = event;
        memcpy(frozen.event, row.event, sizeof frozen.event);
        if (!contracts_bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row)) return false;
        if (!contracts_bench_fold(STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen)) return false;
    }
    return true;
}

static contracts_walk november(const contracts_world *world) {
    contracts_walk walk = {.world = world, .range = {contracts_bench_day("2026-11-01"), contracts_bench_day("2026-11-30")}};
    return walk;
}

static size_t load_whole(const contracts_walk *wanted) {
    contracts_found found = {.items = whole, .cap = ROOM};
    size_t count;
    memset(whole, 0, sizeof whole);
    count = contracts_findings_next(wanted, &found);
    return found.matched == count ? count : 0;
}

static size_t join_pages(const contracts_walk *wanted, size_t cap) {
    static contracts_finding page[ROOM];
    contracts_found found = {.items = page, .cap = cap};
    size_t total = 0;
    memset(joined, 0, sizeof joined);
    for (int round = 0; round < PAGES_MOST; round++) {
        size_t count = contracts_findings_next(wanted, &found);
        if (count == 0) return found.matched == 0 ? total : 0;
        if (total + count > ROOM) return 0;
        memcpy(&joined[total], page, count * sizeof page[0]);
        total += count;
    }
    return 0;
}

static size_t twins(size_t count) {
    size_t total = 0;
    for (size_t index = 1; index < count; index++) total += memcmp(&whole[index - 1], &whole[index], sizeof whole[0]) == 0 ? 1u : 0u;
    return total;
}

static void t_the_pages_joined_are_the_whole_list_twins_included(ctest_t *test) {
    static const size_t caps[] = {1, 2, 3, 7, 64, 511, 1024};
    contracts_world world = contracts_bench_world();
    contracts_walk wanted = november(&world);
    size_t count;
    CHECK(test, crowded(FEW_NIGHTS) && twin_events());
    count = load_whole(&wanted);
    CHECK(test, count > 64);
    CHECK(test, twins(count) >= 2 * (TWINS - 2));
    for (size_t index = 0; index < sizeof caps / sizeof caps[0]; index++) {
        CHECK_EQ_U64(test, join_pages(&wanted, caps[index]), count);
        CHECK_EQ_MEM(test, joined, sizeof joined, whole, sizeof whole);
    }
}

static void t_a_page_tells_how_many_were_left_with_it(ctest_t *test) {
    contracts_finding page[10];
    contracts_world world = contracts_bench_world();
    contracts_walk wanted = november(&world);
    contracts_found found = {.items = page, .cap = 10};
    size_t count;
    CHECK(test, crowded(FEW_NIGHTS));
    count = load_whole(&wanted);
    CHECK_EQ_U64(test, contracts_findings_next(&wanted, &found), 10);
    CHECK_EQ_U64(test, found.matched, count);
    CHECK_EQ_U64(test, contracts_findings_next(&wanted, &found), 10);
    CHECK_EQ_U64(test, found.matched, count - 10);
    found.repeats = 0;
    CHECK_EQ_U64(test, contracts_findings_next(&wanted, &found), 10);
    CHECK_EQ_U64(test, found.matched, count);
}

static size_t keep(const contracts_walk *wanted, size_t count) {
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) {
        if (whole[index].person == 0 ? wanted->without_months : wanted->person != 0 && whole[index].person != wanted->person) continue;
        if (wanted->blocking_only && !contracts_blocking(whole[index].rule)) continue;
        whole[kept++] = whole[index];
    }
    memset(&whole[kept], 0, (ROOM - kept) * sizeof whole[0]);
    return kept;
}

static void t_a_person_and_no_months_leave_out_exactly_the_others(ctest_t *test) {
    contracts_world world = contracts_bench_world();
    contracts_walk plain = november(&world);
    CHECK(test, crowded(FEW_NIGHTS));
    for (uint32_t person = 0; person <= BENCH_EVA; person++) {
        for (unsigned choice = 0; choice < 3; choice++) {
            contracts_walk wanted = plain;
            size_t kept;
            wanted.person = person;
            wanted.without_months = choice != 0;
            wanted.blocking_only = choice == 2;
            kept = keep(&wanted, load_whole(&plain));
            CHECK_EQ_U64(test, join_pages(&wanted, 5), kept);
            CHECK_EQ_MEM(test, joined, sizeof joined, whole, sizeof whole);
        }
    }
}

static void t_the_breaks_of_a_month_are_counted_without_a_room(ctest_t *test) {
    contracts_world world = contracts_bench_world();
    contracts_walk wanted = november(&world);
    contracts_breaks breaks;
    size_t count;
    uint32_t seen = 0;
    CHECK(test, crowded(FEW_NIGHTS));
    wanted.blocking_only = true;
    count = load_whole(&wanted);
    CHECK(test, count > BENCH_FINDINGS_CAP);
    for (size_t index = 0; index < count; index++) seen |= 1u << whole[index].rule;
    breaks = contracts_breaks_of(&world, contracts_bench_month("2026-11"));
    CHECK_EQ_U64(test, breaks.findings, count);
    CHECK_EQ_U64(test, breaks.rules, (uint64_t)__builtin_popcount(seen));
    CHECK(test, breaks.rules >= 2);
}

static void t_a_world_or_a_month_that_is_none_has_no_breaks(ctest_t *test) {
    contracts_world world = contracts_bench_world();
    contracts_world empty = {.book = NULL, .reader = world.reader};
    CHECK(test, crowded(1));
    CHECK(test, contracts_breaks_of(&world, contracts_bench_month("2026-11")).findings > 0);
    CHECK_EQ_U64(test, contracts_breaks_of(&world, contracts_bench_month("2026-12")).findings, 0);
    CHECK_EQ_U64(test, contracts_breaks_of(&world, 0).findings, 0);
    CHECK_EQ_U64(test, contracts_breaks_of(NULL, contracts_bench_month("2026-11")).findings, 0);
    CHECK_EQ_U64(test, contracts_breaks_of(&empty, contracts_bench_month("2026-11")).rules, 0);
}

CTEST_SUITE("contracts_pages",
            {"the_pages_joined_are_the_whole_list_twins_included", t_the_pages_joined_are_the_whole_list_twins_included},
            {"a_page_tells_how_many_were_left_with_it", t_a_page_tells_how_many_were_left_with_it},
            {"a_person_and_no_months_leave_out_exactly_the_others", t_a_person_and_no_months_leave_out_exactly_the_others},
            {"the_breaks_of_a_month_are_counted_without_a_room", t_the_breaks_of_a_month_are_counted_without_a_room},
            {"a_world_or_a_month_that_is_none_has_no_breaks", t_a_world_or_a_month_that_is_none_has_no_breaks})

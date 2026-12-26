#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/nodehealth/nodehealth.h"

enum { NODES = 24, STARTS = 7, BEGIN_MS = 1000000, PAUSED_MS = BEGIN_MS + 15000 };

typedef struct slow_case {
    uint32_t turn_ms;
    uint32_t suspect_ms;
    uint32_t away_ms;
} slow_case;

static nodehealth health;
static nodework_node_changed changes[NODES];

static uint32_t turn(uint64_t now_ms) {
    return nodehealth_turn(&health, now_ms, changes, NODES);
}

static bool turns_one(uint64_t now_ms, uint16_t node, uint8_t state) {
    return turn(now_ms) == 1u && changes[0].node == node && changes[0].health == state;
}

static void frame(uint16_t node, uint64_t now_ms) {
    const nodehealth_sign sign = {.node = node};
    nodehealth_heard(&health, &sign, now_ms);
}

static void beat(uint16_t node, uint64_t echo_ms, uint64_t now_ms) {
    const nodehealth_sign sign = {.echo_ms = echo_ms, .echo_starts = STARTS, .node = node};
    nodehealth_heard(&health, &sign, now_ms);
}

static bool begin_healthy(uint16_t nodes) {
    bool good = nodehealth_init(&health, ((uint32_t)1 << nodes) - 1u, STARTS, BEGIN_MS);
    for (uint16_t node = 0; node < nodes; node++) {
        beat(node, BEGIN_MS, BEGIN_MS);
    }
    return good && turn(BEGIN_MS) == nodes;
}

static void t_a_node_heard_after_the_start_is_reported_healthy_once(ctest_t *test) {
    CHECK(test, nodehealth_init(&health, 1u << 23, STARTS, BEGIN_MS));
    CHECK_EQ_U64(test, turn(BEGIN_MS), 0);
    beat(23, BEGIN_MS, BEGIN_MS + 1000);
    CHECK(test, turns_one(BEGIN_MS + 1000, 23, NODEWORK_HEALTHY));
    beat(23, BEGIN_MS + 1000, BEGIN_MS + 2000);
    CHECK_EQ_U64(test, turn(BEGIN_MS + 2000), 0);
}

static void t_a_node_never_heard_is_away_after_sixty_seconds(ctest_t *test) {
    CHECK(test, nodehealth_init(&health, 1, STARTS, BEGIN_MS));
    for (uint32_t past = 1000; past < 60000u; past += 1000u) {
        CHECK_EQ_U64(test, turn(BEGIN_MS + past), 0);
    }
    CHECK_EQ_U64(test, turn(BEGIN_MS + 59999), 0);
    CHECK(test, turns_one(BEGIN_MS + 60000, 0, NODEWORK_AWAY));
}

static void t_silence_is_reported_once_per_change(ctest_t *test) {
    uint64_t now_ms = BEGIN_MS + 5000;
    CHECK(test, begin_healthy(1));
    CHECK_EQ_U64(test, turn(BEGIN_MS + 2500), 0);
    CHECK_EQ_U64(test, turn(BEGIN_MS + 4999), 0);
    CHECK(test, turns_one(now_ms, 0, NODEWORK_SUSPECT));
    while (now_ms < BEGIN_MS + 59000) {
        now_ms += 1000u;
        CHECK_EQ_U64(test, turn(now_ms), 0);
    }
    CHECK_EQ_U64(test, turn(BEGIN_MS + 59999), 0);
    CHECK(test, turns_one(BEGIN_MS + 60000, 0, NODEWORK_AWAY));
    CHECK_EQ_U64(test, turn(BEGIN_MS + 61000), 0);
    frame(0, BEGIN_MS + 62000);
    CHECK(test, turns_one(BEGIN_MS + 62000, 0, NODEWORK_SUSPECT));
    beat(0, BEGIN_MS + 62000, BEGIN_MS + 63000);
    CHECK(test, turns_one(BEGIN_MS + 63000, 0, NODEWORK_HEALTHY));
}

static void t_a_node_that_does_not_hear_the_head_is_suspect(ctest_t *test) {
    CHECK(test, begin_healthy(1));
    for (uint32_t past = 1000; past <= 5000u; past += 1000u) {
        beat(0, BEGIN_MS, BEGIN_MS + past);
        CHECK_EQ_U64(test, turn(BEGIN_MS + past), 0);
    }
    beat(0, BEGIN_MS, BEGIN_MS + 5001);
    CHECK(test, turns_one(BEGIN_MS + 5001, 0, NODEWORK_SUSPECT));
    for (uint32_t past = 6000; past <= 70000u; past += 1000u) {
        beat(0, BEGIN_MS, BEGIN_MS + past);
        CHECK_EQ_U64(test, turn(BEGIN_MS + past), 0);
    }
    beat(0, BEGIN_MS + 66000, BEGIN_MS + 71000);
    CHECK(test, turns_one(BEGIN_MS + 71000, 0, NODEWORK_HEALTHY));
}

static void t_an_echo_that_proves_nothing_does_not_count(ctest_t *test) {
    static const nodehealth_sign signs[] = {
        {.node = 0},
        {.echo_ms = BEGIN_MS, .echo_starts = STARTS - 1, .node = 0},
        {.echo_ms = BEGIN_MS, .echo_starts = STARTS + 1, .node = 0},
        {.echo_ms = BEGIN_MS + 1, .echo_starts = STARTS, .node = 0},
        {.echo_ms = UINT64_MAX, .echo_starts = STARTS, .node = 0},
    };
    for (size_t index = 0; index < sizeof signs / sizeof signs[0]; index++) {
        CHECK(test, nodehealth_init(&health, 1, STARTS, BEGIN_MS));
        nodehealth_heard(&health, &signs[index], BEGIN_MS);
        CHECK_EQ_U64(test, turn(BEGIN_MS), 0);
    }
    CHECK(test, nodehealth_init(&health, 1, STARTS, 0));
    frame(0, 0);
    CHECK_EQ_U64(test, turn(0), 0);
    beat(0, 0, 0);
    CHECK(test, turns_one(0, 0, NODEWORK_HEALTHY));
}

static void t_a_late_beat_does_not_take_back_a_newer_echo(ctest_t *test) {
    CHECK(test, begin_healthy(1));
    beat(0, BEGIN_MS + 2000, BEGIN_MS + 2000);
    beat(0, BEGIN_MS + 1000, BEGIN_MS + 2000);
    CHECK_EQ_U64(test, turn(BEGIN_MS + 2000), 0);
    frame(0, BEGIN_MS + 4500);
    CHECK_EQ_U64(test, turn(BEGIN_MS + 4500), 0);
    frame(0, BEGIN_MS + 7000);
    CHECK_EQ_U64(test, turn(BEGIN_MS + 7000), 0);
    CHECK(test, turns_one(BEGIN_MS + 7001, 0, NODEWORK_SUSPECT));
}

static void t_a_pause_of_fifteen_seconds_makes_no_node_suspect(ctest_t *test) {
    CHECK(test, begin_healthy(3));
    beat(1, BEGIN_MS, PAUSED_MS);
    frame(2, PAUSED_MS);
    CHECK_EQ_U64(test, turn(PAUSED_MS), 0);
    beat(1, BEGIN_MS, PAUSED_MS + 1000);
    frame(2, PAUSED_MS + 1000);
    CHECK_EQ_U64(test, turn(PAUSED_MS + 1000), 0);
    beat(1, PAUSED_MS + 1000, PAUSED_MS + 3000);
    frame(2, PAUSED_MS + 3000);
    CHECK_EQ_U64(test, turn(PAUSED_MS + 3999), 0);
    CHECK(test, turns_one(PAUSED_MS + 4000, 0, NODEWORK_SUSPECT));
    CHECK(test, turns_one(PAUSED_MS + 4001, 2, NODEWORK_SUSPECT));
}

static void t_a_pause_moves_no_deadline_beyond_now(ctest_t *test) {
    CHECK(test, begin_healthy(1));
    beat(0, PAUSED_MS - 1000, PAUSED_MS - 500);
    CHECK_EQ_U64(test, turn(PAUSED_MS), 0);
    CHECK_EQ_U64(test, turn(PAUSED_MS + 2500), 0);
    CHECK_EQ_U64(test, turn(PAUSED_MS + 4999), 0);
    CHECK(test, turns_one(PAUSED_MS + 5000, 0, NODEWORK_SUSPECT));
}

static uint64_t past_until(uint8_t state, uint64_t past, uint32_t turn_ms) {
    for (uint32_t turns = 0; turns < 100u; turns++) {
        past += turn_ms;
        if (turn(BEGIN_MS + past) == 1u) {
            return changes[0].health == state ? past : 0u;
        }
    }
    return 0;
}

static void t_a_silent_node_is_away_although_every_turn_takes_1100_ms(ctest_t *test) {
    static const slow_case cases[] = {{1100, 5500, 60500}, {3000, 6000, 60000}, {3001, 15005, 180060}, {3500, 17500, 210000}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        uint64_t suspect_ms = 0;
        CHECK(test, begin_healthy(1));
        suspect_ms = past_until(NODEWORK_SUSPECT, 0, cases[index].turn_ms);
        CHECK_EQ_U64(test, suspect_ms, cases[index].suspect_ms);
        CHECK_EQ_U64(test, past_until(NODEWORK_AWAY, suspect_ms, cases[index].turn_ms), cases[index].away_ms);
    }
}

static void t_a_change_without_a_place_comes_with_the_next_turn(ctest_t *test) {
    uint16_t next = 0;
    CHECK(test, begin_healthy(NODES));
    CHECK_EQ_U64(test, turn(BEGIN_MS + 3000), 0);
    CHECK_EQ_U64(test, nodehealth_turn(&health, BEGIN_MS + 5000, NULL, 0), 0);
    for (uint32_t left = NODES; left > 0u; left -= left < 10u ? left : 10u) {
        uint32_t count = nodehealth_turn(&health, BEGIN_MS + 5000, changes, 10);
        CHECK_EQ_U64(test, count, left < 10u ? left : 10u);
        for (uint32_t index = 0; index < count && index < 10u; index++) {
            CHECK(test, changes[index].node == next && changes[index].health == NODEWORK_SUSPECT);
            next++;
        }
    }
    CHECK_EQ_U64(test, turn(BEGIN_MS + 5000), 0);
}

static void t_only_watched_nodes_are_reported(ctest_t *test) {
    CHECK(test, nodehealth_init(&health, 1u << 1 | 1u << 23, STARTS, BEGIN_MS));
    for (uint32_t node = 0; node <= NODES; node++) {
        beat((uint16_t)node, BEGIN_MS, BEGIN_MS);
    }
    beat(UINT16_MAX, BEGIN_MS, BEGIN_MS);
    CHECK_EQ_U64(test, turn(BEGIN_MS), 2);
    CHECK(test, changes[0].node == 1u && changes[1].node == 23u);
}

static void t_a_bad_beginning_is_refused(ctest_t *test) {
    const nodehealth_sign unborn = {.echo_ms = BEGIN_MS, .node = 0};
    CHECK(test, !nodehealth_init(&health, 0, STARTS, BEGIN_MS));
    CHECK(test, !nodehealth_init(&health, 1u << 24 | 1u, STARTS, BEGIN_MS));
    beat(0, BEGIN_MS, BEGIN_MS);
    CHECK_EQ_U64(test, turn(BEGIN_MS), 0);
    CHECK(test, !nodehealth_init(&health, 1, 0, BEGIN_MS));
    nodehealth_heard(&health, &unborn, BEGIN_MS);
    CHECK_EQ_U64(test, turn(BEGIN_MS), 0);
}

CTEST_SUITE("nodehealth",
            {"a_node_heard_after_the_start_is_reported_healthy_once", t_a_node_heard_after_the_start_is_reported_healthy_once},
            {"a_node_never_heard_is_away_after_sixty_seconds", t_a_node_never_heard_is_away_after_sixty_seconds},
            {"silence_is_reported_once_per_change", t_silence_is_reported_once_per_change},
            {"a_node_that_does_not_hear_the_head_is_suspect", t_a_node_that_does_not_hear_the_head_is_suspect},
            {"an_echo_that_proves_nothing_does_not_count", t_an_echo_that_proves_nothing_does_not_count},
            {"a_late_beat_does_not_take_back_a_newer_echo", t_a_late_beat_does_not_take_back_a_newer_echo},
            {"a_pause_of_fifteen_seconds_makes_no_node_suspect", t_a_pause_of_fifteen_seconds_makes_no_node_suspect},
            {"a_pause_moves_no_deadline_beyond_now", t_a_pause_moves_no_deadline_beyond_now},
            {"a_silent_node_is_away_although_every_turn_takes_1100_ms", t_a_silent_node_is_away_although_every_turn_takes_1100_ms},
            {"a_change_without_a_place_comes_with_the_next_turn", t_a_change_without_a_place_comes_with_the_next_turn},
            {"only_watched_nodes_are_reported", t_only_watched_nodes_are_reported},
            {"a_bad_beginning_is_refused", t_a_bad_beginning_is_refused})

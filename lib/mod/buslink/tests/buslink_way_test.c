#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/tests/buslinkbench.h"

static const buslinkbench_way way = {.list = 2, .system = 1};
static const buslinkbench_way same_list = {.list = 2, .system = 2};
static const buslinkbench_way same_system = {.list = 3, .system = 1};

typedef enum way_answer { WAY_GIVES = 0, WAY_IS_SILENT, WAY_TELLS_THE_HOLE } way_answer;

typedef struct way_sent {
    const buslinkbench_way *way;
    uint64_t seq;
    uint64_t before;
    way_answer answer;
} way_sent;

static bool answered(const way_sent *sent) {
    const buslink_hole hole = {.list = sent->way->list, .system = sent->way->system, .last = buslinkbench_last(*sent->way),
                               .before = sent->before, .seq = sent->seq};
    if (!buslinkbench_count_sent(*sent->way, sent->seq, sent->before)) return false;
    if (sent->answer == WAY_GIVES) return buslinkbench_gave(sent->seq) && buslinkbench_last(*sent->way) == sent->seq;
    return sent->answer == WAY_IS_SILENT ? buslinkbench_gave_nothing() : buslinkbench_told_hole(&hole);
}

static void check_story(ctest_t *test, const way_sent *story, uint32_t count) {
    CHECK(test, buslinkbench_open());
    for (uint32_t index = 0; index < count; index++) CHECK(test, answered(&story[index]));
}

static void t_an_event_arrives_once_when_it_is_sent_three_times(ctest_t *test) {
    static const way_sent story[] = {
        {&way, 5, 0, WAY_GIVES},     {&way, 9, 5, WAY_GIVES},     {&way, 9, 5, WAY_IS_SILENT},
        {&way, 9, 5, WAY_IS_SILENT}, {&way, 5, 0, WAY_IS_SILENT}, {&way, 7, 9, WAY_IS_SILENT},
    };
    check_story(test, story, sizeof story / sizeof story[0]);
    CHECK_EQ_U64(test, buslinkbench_last(way), 9);
    CHECK_EQ_U64(test, buslinkbench_seen.counted, 2);
}

static void t_a_hole_stops_the_way_and_is_closed(ctest_t *test) {
    static const way_sent story[] = {
        {&way, 5, 0, WAY_GIVES},         {&way, 9, 8, WAY_TELLS_THE_HOLE}, {&way, 10, 9, WAY_IS_SILENT},
        {&same_list, 3, 0, WAY_GIVES},   {&same_system, 4, 0, WAY_GIVES},  {&way, 8, 5, WAY_GIVES},
        {&way, 9, 8, WAY_GIVES},         {&way, 10, 9, WAY_GIVES},
    };
    check_story(test, story, sizeof story / sizeof story[0]);
    CHECK_EQ_U64(test, buslinkbench_seen.counted, 6);
}

static void t_each_new_hole_is_told_once(ctest_t *test) {
    static const way_sent story[] = {
        {&way, 2, 1, WAY_TELLS_THE_HOLE}, {&way, 2, 1, WAY_IS_SILENT}, {&way, 1, 0, WAY_GIVES},
        {&way, 3, 2, WAY_TELLS_THE_HOLE}, {&way, 3, 2, WAY_IS_SILENT},
    };
    check_story(test, story, sizeof story / sizeof story[0]);
    CHECK_EQ_U64(test, buslinkbench_last(way), 1);
}

static void t_the_event_is_the_same_bytes_and_carries_the_time_of_here(ctest_t *test) {
    static const unsigned char *payload;
    const buslinkbench_count count = {.number = 77};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_COUNT, 1, 0);
    ev_head head = {0};
    event.bytes = sizeof count;
    CHECK(test, buslinkbench_open() && buslinkbench_send(&event, &count) && buslinkbench_gave(77));
    CHECK(test, evtest_output(&buslinkbench_kit.bench, 0, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, BUSLINKBENCH_TIME_HERE_US);
    CHECK_EQ_U64(test, head.cause, head.seq - 1);
}

static void t_the_largest_event_is_given_on(ctest_t *test) {
    static _Alignas(8) unsigned char largest[BUSLINK_EVENT_MOST];
    const evtest_expect wanted = {.kind = BUSLINKBENCH_NOTE, .len = sizeof largest, .payload = largest};
    const buslinkbench_note note = {.number = 1, .text_bytes = BUSLINKBENCH_TEXT_MOST};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_NOTE, 1, 0);
    memset(largest, 'a', sizeof largest);
    memcpy(largest, &note, sizeof note);
    event.bytes = sizeof largest;
    CHECK(test, buslinkbench_open() && buslinkbench_send(&event, largest));
    CHECK(test, evtest_only_output(&buslinkbench_kit.bench, &wanted));
}

static void t_the_stored_events_give_the_same_ways(ctest_t *test) {
    static buslink_state before;
    CHECK(test, buslinkbench_open());
    CHECK(test, buslinkbench_count_sent(way, 1, 0) && buslinkbench_count_sent(way, 4, 3) && buslinkbench_count_sent(same_list, 6, 0));
    before = buslinkbench_ways;
    CHECK(test, evtest_kit_refold(&buslinkbench_kit) == EVTEST_OK);
    CHECK(test, memcmp(&before, &buslinkbench_ways, sizeof before) == 0);
    CHECK_EQ_U64(test, buslinkbench_last(way), 1);
    CHECK_EQ_U64(test, buslinkbench_last(same_list), 6);
}

CTEST_SUITE("buslink_way",
            {"an_event_arrives_once_when_it_is_sent_three_times", t_an_event_arrives_once_when_it_is_sent_three_times},
            {"a_hole_stops_the_way_and_is_closed", t_a_hole_stops_the_way_and_is_closed},
            {"each_new_hole_is_told_once", t_each_new_hole_is_told_once},
            {"the_event_is_the_same_bytes_and_carries_the_time_of_here", t_the_event_is_the_same_bytes_and_carries_the_time_of_here},
            {"the_largest_event_is_given_on", t_the_largest_event_is_given_on},
            {"the_stored_events_give_the_same_ways", t_the_stored_events_give_the_same_ways})

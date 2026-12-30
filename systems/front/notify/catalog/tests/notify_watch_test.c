#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_watch.h"

static unsigned char payload[sizeof(notify_watch) + NOTIFY_WATCH_SUBJECT_MAX + 1];

static evcat_validity judge(const notify_watch *event, uint32_t tail_bytes) {
    const uint32_t length = sizeof *event + tail_bytes;
    evcat_validity layout;
    memset(payload, 'a', sizeof payload);
    memcpy(payload, event, sizeof *event);
    layout = evcat_layout(&notify_watch_began_entry, payload, length);
    return layout == EVCAT_VALID ? evcat_values(&notify_watch_began_entry, payload, length) : layout;
}

static void t_both_have_one_layout_and_come_from_outside(ctest_t *test) {
    CHECK_EQ_STR(test, notify_watch_began_entry.name, "notify.watch_began");
    CHECK_EQ_STR(test, notify_watch_over_entry.name, "notify.watch_over");
    CHECK(test, notify_watch_began_entry.fields == notify_watch_over_entry.fields);
    CHECK_EQ_U64(test, notify_watch_over_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, notify_watch_over_entry.field_count, 6);
    CHECK_EQ_U64(test, notify_watch_over_entry.tail_max_bytes, 48);
    CHECK_EQ_I64(test, notify_watch_began_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_watch_over_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_watch_over_entry.use, EV_CONSUMED);
}

static void check_both(ctest_t *test, const notify_watch *event, bool good) {
    CHECK_EQ_I64(test, judge(event, event->subject_bytes) == EVCAT_VALID, good);
    CHECK_EQ_I64(test, notify_watch_valid(event, event->subject_bytes), good);
}

static void t_the_ranges_at_their_edges(ctest_t *test) {
    notify_watch event = {.value = UINT32_MAX, .limit = UINT32_MAX, .rule = NOTIFY_WATCH_FAILED};
    check_both(test, &event, true);
    event.value++;
    check_both(test, &event, false);
    event = (notify_watch){.limit = -1, .rule = NOTIFY_WATCH_SLOW};
    check_both(test, &event, false);
    event = (notify_watch){.rule = 0};
    check_both(test, &event, false);
    event = (notify_watch){.rule = 8};
    check_both(test, &event, false);
    event = (notify_watch){.rule = NOTIFY_WATCH_ROOM, .subject_bytes = 48};
    check_both(test, &event, true);
    event.subject_bytes++;
    check_both(test, &event, false);
    event = (notify_watch){.rule = NOTIFY_WATCH_TURN, .reserved = {0, 0, 0, 0, 0, 0, 1}};
    check_both(test, &event, false);
}

static void t_only_room_has_a_subject(ctest_t *test) {
    notify_watch event = {.rule = NOTIFY_WATCH_ROOM};
    CHECK(test, !notify_watch_valid(&event, 0));
    event.subject_bytes = 3;
    CHECK(test, notify_watch_valid(&event, 3));
    CHECK(test, !notify_watch_valid(&event, 2));
    for (uint8_t rule = NOTIFY_WATCH_SLOW; rule <= NOTIFY_WATCH_RULE_LAST; rule++) {
        event.rule = rule;
        CHECK_EQ_I64(test, notify_watch_valid(&event, 3), rule == NOTIFY_WATCH_ROOM);
    }
    CHECK(test, !notify_watch_valid(NULL, 0));
}

CTEST_SUITE("notify_watch", {"both_have_one_layout_and_come_from_outside", t_both_have_one_layout_and_come_from_outside},
            {"the_ranges_at_their_edges", t_the_ranges_at_their_edges}, {"only_room_has_a_subject", t_only_room_has_a_subject})

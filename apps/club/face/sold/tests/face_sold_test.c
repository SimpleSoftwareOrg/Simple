#include <stddef.h>

#include "apps/club/face/sold/face_sold.h"
#include "ctest/ctest.h"

static const void *nothing(void *context, const char *name, size_t bytes) {
    (void)context;
    (void)name;
    (void)bytes;
    return NULL;
}

static void t_a_missing_state_gives_no_card(ctest_t *test) {
    static mix_views_bar_scratch bar;
    static mix_attend_door_scratch door;
    static unsigned char place[64];
    uint32_t bytes = 0;
    const face_sold_ask ask = {.state = nothing, .place = place, .capacity = sizeof place, .bytes = &bytes, .night = 20834};
    CHECK(test, !face_sold_bar(&ask, &bar));
    CHECK(test, !face_sold_door(&ask, &door));
    CHECK_EQ_U64(test, bytes, 0);
}

CTEST_SUITE("face_sold", {"a_missing_state_gives_no_card", t_a_missing_state_gives_no_card})

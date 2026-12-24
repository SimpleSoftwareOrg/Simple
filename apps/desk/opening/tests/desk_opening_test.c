#include <string.h>

#include "apps/desk/maps/desk_maps.h"
#include "apps/desk/opening/desk_opening.h"
#include "ctest/ctest.h"

typedef struct link_twin {
    desk_link_pair pair;
    uint32_t calls;
    desk_link_answer answer;
} link_twin;

static const desk_pages_plan opening_plan;

static desk_link_answer twin_write(void *context, const desk_pages_plan *loaded, const desk_link_pair *wanted) {
    link_twin *twin = context;
    twin->pair = *wanted;
    twin->calls += loaded == &opening_plan ? 1u : 0u;
    return twin->answer;
}

static bool note_release(desk_opening *opening, desk_app_keys *keys, uint64_t request_num) {
    unsigned char payload[sizeof(work_page_release_wanted)];
    work_page_release_wanted wanted = {.request_num = request_num, .run_id = 7u, .state = WORK_PAGE_STATE_RELEASE_FIRST};
    memcpy(payload, &wanted, sizeof wanted);
    return desk_opening_note(opening, keys, WORK_PAGE_RELEASE_WANTED, (ev_bytes){.bytes = payload, .len = sizeof payload});
}

static void t_every_key_of_the_chord_goes_up_and_alt_first(ctest_t *test) {
    desk_opening opening = {0};
    desk_app_keys keys = {0};
    work_page_released released;
    CHECK(test, note_release(&opening, &keys, 5u));
    CHECK_EQ_U64(test, desk_app_keys_first(&keys), GUESTMON_KEY_ALT);
    for (uint32_t left = 5u; left > 0u; left--) {
        CHECK(test, desk_app_keys_any(&keys));
        opening.button_down = 0u;
        CHECK(test, !desk_opening_released(&opening, &keys, &released));
        opening.button_down = 1u;
        desk_app_keys_set(&keys, desk_app_keys_first(&keys), false);
    }
    CHECK(test, !desk_app_keys_any(&keys));
    CHECK(test, !desk_opening_released(&opening, &keys, &released));
    opening.button_down = 0u;
    CHECK(test, desk_opening_released(&opening, &keys, &released));
    CHECK_EQ_U64(test, released.request_num, 5);
    CHECK_EQ_U64(test, released.run_id, 7);
}

static void t_a_second_order_begins_again(ctest_t *test) {
    desk_opening opening = {0};
    desk_app_keys keys = {0};
    CHECK(test, note_release(&opening, &keys, 5u));
    keys = (desk_app_keys){0};
    opening.button_down = 0u;
    CHECK(test, note_release(&opening, &keys, 6u));
    CHECK_EQ_U64(test, desk_app_keys_first(&keys), GUESTMON_KEY_ALT);
    CHECK_EQ_U64(test, opening.button_down, 1);
    CHECK_EQ_U64(test, opening.release_num, 6);
}

static bool answers(desk_link_answer answer, uint8_t said) {
    link_twin twin = {.answer = answer};
    desk_opening_port port = {.context = &twin, .write = twin_write};
    desk_opening opening = {.link = {.request_num = 9u, .run_id = 3u, .plan_hash = {1u}, .site_hash = {2u}}, .link_wanted = 1u};
    work_page_link_written written;
    return desk_opening_link(&opening, &port, &opening_plan, &written) && written.answer == said && written.request_num == 9u &&
           written.run_id == 3u && twin.pair.plan_hash[0] == 1u && twin.pair.site_hash[0] == 2u && twin.calls == 1u &&
           !desk_opening_link(&opening, &port, &opening_plan, &written) && twin.calls == 1u;
}

static void t_the_link_is_written_once_and_the_answer_is_passed_on(ctest_t *test) {
    CHECK(test, answers(DESK_LINK_WRITTEN, WORK_PAGE_LINK_GOOD));
    CHECK(test, answers(DESK_LINK_OTHER_PLAN, WORK_PAGE_LINK_OTHER_PLAN));
    CHECK(test, answers(DESK_LINK_HOST_NOT_LISTED, WORK_PAGE_LINK_HOST_NOT_LISTED));
    CHECK(test, answers(DESK_LINK_CANNOT_WRITE, WORK_PAGE_LINK_CANNOT_WRITE));
}

static void t_without_a_folder_the_answer_is_cannot_write(ctest_t *test) {
    desk_opening opening = {0};
    desk_app_keys keys = {0};
    desk_opening_port port = {0};
    work_page_link_wanted wanted = {.request_num = 4u, .run_id = 2u};
    unsigned char payload[sizeof wanted];
    work_page_link_written written;
    memcpy(payload, &wanted, sizeof wanted);
    CHECK(test, !desk_opening_note(&opening, &keys, WORK_PAGE_LINK_WANTED, (ev_bytes){.bytes = payload, .len = sizeof payload - 1u}));
    CHECK(test, !desk_opening_link(&opening, &port, &opening_plan, &written));
    CHECK(test, !desk_opening_note(&opening, &keys, WORK_PAGE_LINK_WANTED, (ev_bytes){.bytes = payload, .len = sizeof payload}));
    CHECK(test, !desk_app_keys_any(&keys));
    CHECK(test, desk_opening_link(&opening, &port, &opening_plan, &written));
    CHECK_EQ_U64(test, written.answer, WORK_PAGE_LINK_CANNOT_WRITE);
    CHECK_EQ_U64(test, written.request_num, 4);
}

CTEST_SUITE("desk_opening",
            {"every_key_of_the_chord_goes_up_and_alt_first", t_every_key_of_the_chord_goes_up_and_alt_first},
            {"a_second_order_begins_again", t_a_second_order_begins_again},
            {"the_link_is_written_once_and_the_answer_is_passed_on", t_the_link_is_written_once_and_the_answer_is_passed_on},
            {"without_a_folder_the_answer_is_cannot_write", t_without_a_folder_the_answer_is_cannot_write})

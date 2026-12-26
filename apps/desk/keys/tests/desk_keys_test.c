#include "apps/desk/keys/desk_keys.h"
#include "ctest/ctest.h"

static desk_app_keys keys_down;
static desk_release keys_release;

static void keys_answer(uint16_t code, uint8_t pressed, bool done) {
    keys_release.active = 1u;
    desk_keys_sent(&keys_down, &keys_release, code, pressed);
    if (done) desk_keys_done(&keys_down, &keys_release);
    else desk_keys_failed(&keys_release);
}

static void t_the_release_of_the_tab_does_not_forget_the_refusals(ctest_t *test) {
    keys_answer(GUESTMON_KEY_TAB, 1u, true);
    CHECK_EQ_U64(test, keys_release.tab_left, 1u);
    keys_answer(GUESTMON_KEY_TAB, 0u, false);
    keys_answer(GUESTMON_KEY_TAB, 0u, true);
    CHECK_EQ_U64(test, keys_release.refused, 1u);
    keys_answer(GUESTMON_KEY_SPACE, 0u, true);
    CHECK_EQ_U64(test, keys_release.refused, 0u);
    CHECK_EQ_U64(test, keys_release.tab_left, 0u);
}

CTEST_SUITE("desk_keys",
            {"the_release_of_the_tab_does_not_forget_the_refusals",
             t_the_release_of_the_tab_does_not_forget_the_refusals})

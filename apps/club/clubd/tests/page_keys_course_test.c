#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "ctest/ctest.h"

enum { COURSE_SEND_MS = 720000, COURSE_LINES = 2048 };

static const char LINES[] = "PAGE_BLOCKS=on\nPAGE_LINKS=store=https://store.example.org\n";

static bool course_runs(uint32_t times) {
    return hostsim_run_for(&clubd_kit_sim, times * COURSE_SEND_MS) == HOSTSIM_RUNNING;
}

static void course_add(uint32_t key) {
    store_kit_made.entries[key].there = true;
    store_kit_made.entries[key].version++;
}

static bool course_stops(ctest_t *test) {
    bool ready = store_kit_club(LINES);
    CHECK(test, ready);
    if (!ready) return false;
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    ready = store_kit_settle() && posts_kit_plan(POSTS_KIT_WAITING, 120) && course_runs(1);
    CHECK(test, ready && posts_kit_look("/", "page01") && page_kit_says("Posts to Telegram wait until it is added."));
    return ready;
}

static void t_a_post_goes_by_itself_once_the_key_is_added(ctest_t *test) {
    if (!course_stops(test)) return;
    const uint32_t before = keys_kit_sent.posts;
    course_add(STORE_KIT_LIVE);
    CHECK(test, store_kit_settle() && course_runs(1));
    CHECK_EQ_U64(test, keys_kit_sent.posts, before + 1u);
    CHECK(test, posts_kit_look("/", "page01") && !page_kit_says("Posts to Telegram wait"));
}

static bool course_promises_nothing(const char *address, const char *words) {
    return posts_kit_look(address, "page01") && page_kit_says(words) && !page_kit_says("go out at once");
}

static void t_a_channel_switched_off_by_hand_stays_off(ctest_t *test) {
    static const char words[] = "Posts to Telegram wait until it is added. The channel stays off until a person switches it on.";
    if (!course_stops(test)) return;
    const uint32_t before = keys_kit_sent.posts;
    CHECK(test, posts_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":false"));
    CHECK(test, course_promises_nothing("/", words) && course_promises_nothing("/posts", "The channel stays off"));
    course_add(STORE_KIT_LIVE);
    CHECK(test, store_kit_settle() && course_runs(1));
    CHECK_EQ_U64(test, keys_kit_sent.posts, before);
}

static void t_also_after_a_restart_between_the_adding_and_the_look(ctest_t *test) {
    if (!course_stops(test)) return;
    const uint32_t before = keys_kit_sent.posts;
    course_add(STORE_KIT_LIVE);
    CHECK(test, keys_kit_restart());
    CHECK(test, store_kit_settle() && course_runs(1));
    CHECK_EQ_U64(test, keys_kit_sent.posts, before + 1u);
}

static void t_another_key_that_comes_leaves_the_post_waiting(ctest_t *test) {
    if (!course_stops(test)) return;
    const uint32_t before = keys_kit_sent.posts;
    course_add(STORE_KIT_STAFF);
    CHECK(test, store_kit_settle() && course_runs(1));
    CHECK_EQ_U64(test, keys_kit_sent.posts, before);
    CHECK(test, posts_kit_look("/", "page01") && page_kit_says("Posts to Telegram wait until it is added."));
    course_add(STORE_KIT_LIVE);
    CHECK(test, store_kit_settle() && course_runs(1));
    CHECK_EQ_U64(test, keys_kit_sent.posts, before + 1u);
}

static bool course_locked(const char *address) {
    return posts_kit_look(address, "page01") && page_kit_says("The keys are locked");
}

static void t_without_a_store_there_is_no_card(ctest_t *test) {
    static char lines[COURSE_LINES];
    CHECK(test, store_kit_club(LINES));
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle() && course_locked("/"));
    (void)strcat(strcat(strcat(lines, page_kit_lines), keys_kit_lines), LINES);
    CHECK(test, keys_kit_credentials(keys_kit_owner, lines) && keys_kit_restart() && store_kit_settle());
    CHECK(test, !course_locked("/") && !course_locked("/posts"));
    CHECK(test, page_kit_says("Posts"));
}

CTEST_SUITE("page_keys_course",
            {"a_post_goes_by_itself_once_the_key_is_added", t_a_post_goes_by_itself_once_the_key_is_added},
            {"a_channel_switched_off_by_hand_stays_off", t_a_channel_switched_off_by_hand_stays_off},
            {"also_after_a_restart_between_the_adding_and_the_look", t_also_after_a_restart_between_the_adding_and_the_look},
            {"another_key_that_comes_leaves_the_post_waiting", t_another_key_that_comes_leaves_the_post_waiting},
            {"without_a_store_there_is_no_card", t_without_a_store_there_is_no_card})

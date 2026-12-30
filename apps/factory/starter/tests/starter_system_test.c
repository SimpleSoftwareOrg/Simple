#include <string.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

static starterkit *const kit = &starterkit_bench;

static const char program[] =
    "#!/bin/sh\n"
    "system=none\n"
    "[ -z \"$STARTER_SYSTEM_money\" ] || system=$(cat \"$STARTER_SYSTEM_money\")\n"
    "echo \"$system\" >>\"$1/starts\"\n"
    "echo ready >&3\n"
    "[ \"$system\" != new ] || exit 9\n"
    "[ \"$system\" != old ] || [ ! -e \"$1/old_is_bad\" ] || exit 9\n"
    "[ ! -e \"$1/words\" ] || { mv \"$1/words\" \"$1/said\"; cat \"$1/said\" >&3; }\n"
    "[ ! -e \"$1/crash\" ] || { rm \"$1/crash\"; exit 9; }\n"
    "exec sleep 60\n";

static bool begin(void) {
    kit->setup.systems[0] = "money";
    kit->setup.system_count = 1;
    return starterkit_good(kit, "before") && starterkit_take(kit, program);
}

static bool say(const char *word, const char *content) {
    verbook_digest digest;
    char line[STARTER_LINE];
    core_buf_t into;
    if (!starterkit_put(kit, "system-money", content, &digest)) return false;
    (void)core_buf_init(&into, line, sizeof line);
    core_buf_put_str(&into, core_str_from_cstr(word));
    starter_hex_put(&into, &digest);
    core_buf_put_char(&into, '\n');
    return starterkit_write(kit, "words", core_buf_cstr(&into));
}

static bool take_old(void) {
    const starter_act act = {.time_ms = 1766570400000, .who = STARTER_PERSON, .reason = "first"};
    verbook_digest digest;
    if (!starterkit_put(kit, "system-money", "old", &digest) || !starterkit_open(kit)) return false;
    return starter_shelf_take(&kit->machine.shelves[1], &act, &digest);
}

static void t_a_crash_with_an_attached_system_goes_back_to_the_old_one(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && begin() && take_old());
    CHECK(test, say("attached money ", "new") && starterkit_write(kit, "crash", ""));
    CHECK(test, starterkit_until_starts(kit, "old\nold\n") && starterkit_ready(kit));
    starterkit_turns(kit, 200);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "old\nold\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "system-money/journal", " change done "), 2);
    CHECK_EQ_U64(test, starterkit_count(kit, "system-money/journal", " back done "), 1);
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back "), 0);
    CHECK(test, kit->machine.note.backs == 0 && kit->machine.pause_ms == 0);
    starterkit_end(kit);
}

static bool old_ran(void) {
    return starterkit_begin(kit) && begin() && take_old() && starterkit_ready(kit);
}

static void t_a_crash_that_repeats_at_once_leaves_the_old_one_too(ctest_t *test) {
    CHECK(test, old_ran());
    CHECK(test, say("attached money ", "new") && starterkit_write(kit, "crash", ""));
    CHECK(test, starterkit_write(kit, "old_is_bad", ""));
    CHECK(test, starterkit_stop(kit));
    CHECK(test, starterkit_open(kit) && starterkit_until_starts(kit, "old\nold\nnone\nnone\n"));
    CHECK(test, starterkit_ready(kit));
    CHECK_EQ_U64(test, kit->machine.note.backs, 0);
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back "), 0);
    starterkit_end(kit);
}

static void t_a_system_attached_again_and_again_does_not_go_in_circles(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && begin());
    CHECK(test, say("attached money ", "calm") && starterkit_take(kit, "#!/bin/sh\necho mad >>\"$1/starts\"\n"
                                                                       "echo ready >&3\ncat \"$1/words\" >&3\nexit 9\n"));
    CHECK(test, starterkit_open(kit) && starterkit_until_starts(kit, "mad\nmad\nmad\nmad\nnone\n"));
    CHECK(test, starterkit_ready(kit));
    CHECK_EQ_U64(test, kit->machine.note.backs, 1);
    starterkit_end(kit);
}

static void t_the_first_version_of_a_system_is_left_out_after_a_crash(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && begin() && say("attached money ", "new"));
    CHECK(test, starterkit_write(kit, "crash", "") && starterkit_open(kit));
    CHECK(test, starterkit_until_starts(kit, "none\nnone\n") && starterkit_ready(kit));
    starterkit_turns(kit, 200);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "none\nnone\n");
    CHECK(test, kit->machine.note.left.count == 1 && kit->machine.note.attached.count == 0);
    starterkit_end(kit);
}

static bool old_names_fill_the_list(void) {
    static const char *const gone[] = {"one", "two", "three", "four"};
    const verbook_digest digest = {{1}};
    bool good = true;
    for (uint32_t index = 0; index < STARTER_SYSTEMS; index++) {
        good = starter_part_put(&kit->machine.note.left, core_str_from_cstr(gone[index]), &digest) && good;
    }
    return good;
}

static void t_a_crashed_system_is_left_out_though_old_names_fill_the_list(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && begin() && say("attached money ", "new"));
    CHECK(test, starterkit_write(kit, "crash", "") && starterkit_open(kit));
    CHECK(test, old_names_fill_the_list());
    CHECK(test, starterkit_until_starts(kit, "none\nnone\n") && starterkit_ready(kit));
    CHECK(test, starter_part_find(&kit->machine.note.left, core_str_from_cstr("money")) != NULL);
    starterkit_end(kit);
}

static void t_an_attached_version_stays_while_nothing_crashes(ctest_t *test) {
    verbook_digest digest;
    CHECK(test, starterkit_begin(kit) && begin() && say("attached money ", "calm"));
    CHECK(test, starterkit_runs(kit));
    starterkit_turns(kit, 300);
    CHECK(test, starter_shelf_current(&kit->machine.shelves[1], &digest) && kit->machine.note.attached.count == 1);
    CHECK(test, starterkit_stop(kit));
    CHECK(test, starterkit_open(kit) && starterkit_until_starts(kit, "none\ncalm\n"));
    starterkit_end(kit);
}

static void t_a_detached_system_is_not_given_again(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && begin() && take_old() && starterkit_write(kit, "words", "detached money\n"));
    CHECK(test, starterkit_ready(kit));
    starterkit_turns(kit, 300);
    CHECK(test, kit->machine.note.attached.count == 0);
    CHECK(test, starterkit_stop(kit));
    CHECK(test, starterkit_open(kit) && starterkit_until_starts(kit, "old\nnone\n"));
    starterkit_end(kit);
}

CTEST_SUITE("starter_system",
            {"a_crash_with_an_attached_system_goes_back_to_the_old_one", t_a_crash_with_an_attached_system_goes_back_to_the_old_one},
            {"a_crash_that_repeats_at_once_leaves_the_old_one_too", t_a_crash_that_repeats_at_once_leaves_the_old_one_too},
            {"a_system_attached_again_and_again_does_not_go_in_circles", t_a_system_attached_again_and_again_does_not_go_in_circles},
            {"the_first_version_of_a_system_is_left_out_after_a_crash", t_the_first_version_of_a_system_is_left_out_after_a_crash},
            {"a_crashed_system_is_left_out_though_old_names_fill_the_list", t_a_crashed_system_is_left_out_though_old_names_fill_the_list},
            {"an_attached_version_stays_while_nothing_crashes", t_an_attached_version_stays_while_nothing_crashes},
            {"a_detached_system_is_not_given_again", t_a_detached_system_is_not_given_again})

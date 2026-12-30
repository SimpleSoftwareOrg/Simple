#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, ROOM = 4 };

static const char declared[] =
    "reldecl 1\nnew tea.cold\nnew tea.warm\nplace orders.list\nplace orders.map\nsays Search orders by place\nend\n";
static reldecl paper;
static relbook_new list[ROOM];

static uint32_t new_for(uint64_t customer) {
    relbook_asker asker = {.customer = customer, .paper = &paper};
    return relbook_for(relbook_bench_book(), &asker, list, ROOM);
}

static bool text_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static void told_until_it_is_sent_back(ctest_t *test) {
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, new_for(ASKER), 1);
    CHECK_EQ_U64(test, list[0].reach, RELEASE_REACH_ALL);
    CHECK(test, relbook_story_stop(1, RELEASE_SEND_BACK));
    CHECK_EQ_U64(test, new_for(ASKER), 0);
}

static void nobody_else_is_told(ctest_t *test) {
    relbook_asker asker = {.customer = ASKER, .paper = &paper};
    CHECK_EQ_U64(test, new_for(0), 0);
    CHECK_EQ_U64(test, new_for(ASKER + 1), 0);
    CHECK_EQ_U64(test, relbook_for(relbook_bench_book(), &asker, list, 0), 0);
    told_until_it_is_sent_back(test);
}

static void t_the_person_is_told_what_is_new(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    story.declaration = declared;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK_EQ_U64(test, new_for(ASKER), 0);
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK_EQ_U64(test, new_for(ASKER), 1);
    CHECK_EQ_U64(test, list[0].release, 1);
    CHECK_EQ_U64(test, list[0].digest[0], 3);
    CHECK_EQ_U64(test, list[0].mark[0], 9);
    CHECK_EQ_U64(test, list[0].project, RELBOOK_STORY_PROJECT);
    CHECK_EQ_U64(test, list[0].commit[0], RELBOOK_STORY_COMMIT);
    CHECK(test, text_is(list[0].system, "till"));
    CHECK_EQ_U64(test, list[0].reach, RELEASE_REACH_SHARE);
    CHECK_EQ_U64(test, list[0].stage, RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, list[0].place_count, 2);
    CHECK(test, text_is(list[0].places[0], "orders.list"));
    CHECK(test, text_is(list[0].places[1], "orders.map"));
    CHECK(test, text_is(list[0].says, "Search orders by place"));
    nobody_else_is_told(test);
}

static void t_a_declared_change_that_never_came_is_named(ctest_t *test) {
    release_figures event;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_found(1, ASKER));
    event = relbook_story_figures(1, 100, 0);
    event.due = 7;
    event.shown = 1;
    event.ready = 0;
    event.wanted = 3;
    event.wrong = 2;
    CHECK(test, relbook_story_send(&event));
    event.due = 1;
    event.shown = 2;
    event.ready = 1;
    CHECK(test, relbook_story_send(&event));
    CHECK_EQ_U64(test, new_for(ASKER), 1);
    CHECK_EQ_U64(test, list[0].not_seen, 4);
    CHECK_EQ_U64(test, relbook_story_row(1)->compared, 200);
    CHECK_EQ_U64(test, relbook_story_row(1)->wanted, 6);
    CHECK_EQ_U64(test, relbook_story_row(1)->wrong, 4);
}

static void t_a_system_nobody_released_serves_the_old_version(ctest_t *test) {
    relbook_service service;
    CHECK(test, relbook_bench_open());
    CHECK(test, !relbook_share(relbook_bench_book(), RELBOOK_STORY_PROJECT, core_str_from_cstr("till"), &service));
    CHECK(test, !service.share.all);
    CHECK(test, service.new_digest == NULL);
    CHECK(test, !relbook_share(relbook_bench_book(), RELBOOK_STORY_PROJECT, (core_str_t){0}, &service));
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_share(relbook_bench_book(), RELBOOK_STORY_PROJECT, core_str_from_cstr("till"), &service));
    CHECK_EQ_U64(test, service.share.release, 1);
    CHECK_EQ_U64(test, service.share.always, 0);
    CHECK_EQ_U64(test, service.old_digest[0], 1);
    CHECK_EQ_U64(test, service.new_digest[0], 3);
}

static void t_twenty_differences_are_kept_for_a_step(ctest_t *test) {
    release_differed event = {.release = 1, .project = RELBOOK_STORY_PROJECT, .sequence = 5, .before = 1, .after = 2, .kind = 3, .field = 4};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK_EQ_U64(test, relbook_differed_left(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1), RELEASE_DIFFERED_MOST);
    CHECK_EQ_U64(test, relbook_differed_left(relbook_bench_book(), RELBOOK_STORY_PROJECT, 2), 0);
    for (uint32_t index = 0; index < RELEASE_DIFFERED_MOST + 1u; index++) {
        CHECK(test, relbook_bench_fold(RELBOOK_BENCH_DIFFERED, &event, sizeof event));
        CHECK_EQ_U64(test, relbook_differed_left(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1),
                     index < RELEASE_DIFFERED_MOST ? RELEASE_DIFFERED_MOST - index - 1u : 0u);
    }
    CHECK(test, relbook_bench_refolds());
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK_EQ_U64(test, relbook_differed_left(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1), RELEASE_DIFFERED_MOST);
}

CTEST_SUITE("relbook_read", {"the_person_is_told_what_is_new", t_the_person_is_told_what_is_new},
            {"a_declared_change_that_never_came_is_named", t_a_declared_change_that_never_came_is_named},
            {"a_system_nobody_released_serves_the_old_version", t_a_system_nobody_released_serves_the_old_version},
            {"twenty_differences_are_kept_for_a_step", t_twenty_differences_are_kept_for_a_step})

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_bench.h"

enum { ASKED_BYTES = 256, LARGE_BODY = 59000, LARGE_ROOM = 60400, LARGE_ARTICLES = 12, MANY_ARTICLES = KNOWHOW_STORE_ROWS + 6 };

typedef enum {
    BEAT_CREATE = 0,
    BEAT_EDIT,
    BEAT_START,
    BEAT_ANSWER,
    BEAT_REPEAT,
    BEAT_IDLE,
    BEAT_STORED,
    BEAT_NOT_STORED,
    BEAT_SHOWS,
    BEAT_RESTORES,
    BEAT_REFOLDS
} beat_kind;

typedef struct beat {
    beat_kind kind;
    uint32_t version;
    const char *text;
    uint8_t outcome;
} beat;

static char asked[ASKED_BYTES];
static uint32_t many[MANY_ARTICLES];

static uint32_t created(const char *arguments) {
    if (strstr(store_bench_ask(KNOWHOW_TOOL_CREATE, arguments), "Created article") == NULL) return 0;
    return store_bench_open_write()->article;
}

static bool updated(uint32_t article, const char *body) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u,\"body\":\"%s\"}", article, body);
    return strstr(store_bench_ask(KNOWHOW_TOOL_UPDATE, asked), "Updated article") != NULL;
}

static bool says(uint16_t tool, uint32_t article, const beat *step) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u,\"version\":%u}", article, step->version);
    return strstr(store_bench_ask(tool, asked), step->text) != NULL;
}

static bool idle(void) {
    return store_bench_open_write()->article == 0u;
}

static bool answered_for(uint32_t article, uint32_t version, uint8_t outcome) {
    const store_bench_write *write = store_bench_open_write();
    return write->article == article && write->version == version && store_bench_answer(outcome);
}

static bool stored(uint32_t article, uint32_t version) {
    const knowhow_keep_version *kept = knowhow_keep_version_of(knowhow_keep_find(store_bench_book(), article), version);
    return kept != NULL && kept->stored == KNOWHOW_KEEP_STORED;
}

static bool looks(uint32_t article, const beat *step) {
    switch (step->kind) {
    case BEAT_IDLE: return idle();
    case BEAT_STORED: return stored(article, step->version);
    case BEAT_NOT_STORED: return !stored(article, step->version);
    case BEAT_SHOWS: return says(KNOWHOW_TOOL_GET, article, step);
    case BEAT_RESTORES: return says(KNOWHOW_TOOL_RESTORE, article, step);
    default: return store_bench_refolds_same();
    }
}

static bool plays(uint32_t *article, const beat *step) {
    switch (step->kind) {
    case BEAT_CREATE: *article = created(step->text); return *article != 0u;
    case BEAT_EDIT: return updated(*article, step->text);
    case BEAT_START: return store_bench_restart();
    case BEAT_ANSWER: return answered_for(*article, step->version, step->outcome);
    case BEAT_REPEAT: return store_bench_answer_again();
    default: return looks(*article, step);
    }
}

static uint32_t played(const beat *story, uint32_t count) {
    uint32_t article = 0;
    uint32_t step = 0;
    if (!store_bench_reset()) return UINT32_MAX;
    while (step < count && plays(&article, &story[step])) step++;
    return step;
}

static void t_a_version_saved_just_before_a_stop_is_shown_and_restored_later(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\"}"},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_EDIT, .text = "Count it twice."},
        {.kind = BEAT_ANSWER, .version = 2},
        {.kind = BEAT_SHOWS, .version = 1, .text = "Count the till."},
        {.kind = BEAT_RESTORES, .version = 1, .text = "version 1 is now version 3"},
        {.kind = BEAT_SHOWS, .version = 3, .text = "Count the till."},
        {.kind = BEAT_STORED, .version = 1},
        {.kind = BEAT_STORED, .version = 2},
        {.kind = BEAT_STORED, .version = 3},
        {.kind = BEAT_REFOLDS},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
}

static void t_quick_edits_before_a_stop_are_all_written_again(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"Closing the bar\",\"body\":\"First.\",\"steps\":[\"Open\",\"Close\"],\"tags\":[\"bar\"]}"},
        {.kind = BEAT_EDIT, .text = "Second."},
        {.kind = BEAT_EDIT, .text = "Third."},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_ANSWER, .version = 2},
        {.kind = BEAT_ANSWER, .version = 3},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_SHOWS, .version = 1, .text = "First."},
        {.kind = BEAT_SHOWS, .version = 2, .text = "Second."},
        {.kind = BEAT_RESTORES, .version = 2, .text = "version 2 is now version 4"},
        {.kind = BEAT_STORED, .version = 4},
        {.kind = BEAT_START},
        {.kind = BEAT_IDLE},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
}

static void t_a_failing_disk_stops_the_run_and_the_next_start_begins_again(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"First\"}"},
        {.kind = BEAT_EDIT, .text = "One"},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1, .outcome = IO_STORED_DISK},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1, .outcome = IO_STORED_REFUSED},
        {.kind = BEAT_ANSWER, .version = 2},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_NOT_STORED, .version = 1},
        {.kind = BEAT_STORED, .version = 2},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_STORED, .version = 1},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
}

static void t_stops_in_the_middle_of_a_run_lose_nothing(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"First\"}"},
        {.kind = BEAT_EDIT, .text = "One"},
        {.kind = BEAT_EDIT, .text = "Two"},
        {.kind = BEAT_START},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_START},
        {.kind = BEAT_STORED, .version = 1},
        {.kind = BEAT_ANSWER, .version = 2},
        {.kind = BEAT_ANSWER, .version = 3},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_STORED, .version = 3},
        {.kind = BEAT_REFOLDS},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
}

static void t_an_edit_during_the_run_keeps_the_replaced_text(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"First\",\"body\":\"One\"}"},
        {.kind = BEAT_EDIT, .text = "Two"},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1, .outcome = IO_STORED_DISK},
        {.kind = BEAT_EDIT, .text = "Three"},
        {.kind = BEAT_ANSWER, .version = 3},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_SHOWS, .version = 2, .text = "was not stored"},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_ANSWER, .version = 2},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_SHOWS, .version = 2, .text = "Two"},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
}

static void t_a_second_answer_for_a_version_changes_nothing(ctest_t *test) {
    static const beat story[] = {
        {.kind = BEAT_CREATE, .text = "{\"title\":\"First\",\"body\":\"One\"}"},
        {.kind = BEAT_START},
        {.kind = BEAT_ANSWER, .version = 1},
        {.kind = BEAT_REPEAT},
        {.kind = BEAT_IDLE},
        {.kind = BEAT_STORED, .version = 1},
    };
    CHECK_EQ_U64(test, played(story, sizeof story / sizeof story[0]), sizeof story / sizeof story[0]);
    CHECK_EQ_U64(test, store_bench_book()->unapplied, 0);
}

static void t_one_start_writes_one_version_a_step_over_all_articles(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    uint32_t third;
    CHECK(test, store_bench_reset());
    first = created("{\"title\":\"First\"}");
    CHECK(test, updated(first, "One"));
    second = created("{\"title\":\"Second\"}");
    CHECK(test, store_bench_answer(IO_STORED_OK));
    third = created("{\"title\":\"Third\"}");
    CHECK_EQ_U64(test, store_bench_open_write()->writes, 4);
    CHECK(test, store_bench_restart());
    CHECK_EQ_U64(test, store_bench_open_write()->writes, 5);
    CHECK(test, answered_for(first, 1, IO_STORED_OK) && answered_for(first, 2, IO_STORED_OK));
    CHECK(test, stored(second, 1) && answered_for(third, 1, IO_STORED_OK));
    CHECK_EQ_U64(test, store_bench_open_write()->writes, 7);
    CHECK_EQ_U64(test, store_bench_open_write()->article, 0);
}

static const char *large(uint32_t index) {
    static const char head[] = "{\"title\":\"Long\",\"body\":\"";
    static char arguments[LARGE_ROOM];
    memcpy(arguments, head, sizeof head - 1u);
    memset(arguments + sizeof head - 1u, "abcdefghijkl"[index], LARGE_BODY);
    memcpy(arguments + sizeof head - 1u + LARGE_BODY, "\"}", 3);
    return arguments;
}

static void t_current_texts_survive_when_the_held_ones_run_out_of_room(ctest_t *test) {
    static const beat shown = {.kind = BEAT_SHOWS, .version = 1, .text = "aaaaaaaa"};
    uint32_t articles[LARGE_ARTICLES];
    uint32_t done = 0;
    CHECK(test, store_bench_reset());
    for (uint32_t index = 0; index < LARGE_ARTICLES; index++) articles[index] = created(large(index));
    CHECK(test, store_bench_restart());
    while (done < LARGE_ARTICLES && answered_for(articles[done], 1, IO_STORED_OK)) done++;
    CHECK_EQ_U64(test, done, LARGE_ARTICLES);
    CHECK(test, idle());
    CHECK(test, updated(articles[0], "short"));
    CHECK(test, looks(articles[0], &shown));
}

static bool created_while_the_disk_refuses(void) {
    if (!store_bench_reset()) return false;
    for (uint32_t index = 0; index < MANY_ARTICLES; index++) {
        (void)snprintf(asked, sizeof asked, "{\"title\":\"Article\",\"body\":\"Text %u.\"}", index);
        many[index] = created(asked);
        if (many[index] == 0u || !store_bench_answer(IO_STORED_DISK)) return false;
    }
    return true;
}

static uint32_t run_to_the_end(void) {
    uint32_t answers = 0;
    while (answers <= MANY_ARTICLES && !idle() && store_bench_answer(IO_STORED_OK)) answers++;
    return answers;
}

static void t_more_current_texts_than_rows_are_all_stored_once_the_disk_works(ctest_t *test) {
    static const beat shown = {.kind = BEAT_SHOWS, .version = 1, .text = "Text 0."};
    uint32_t held = 0;
    CHECK(test, created_while_the_disk_refuses());
    CHECK(test, store_bench_restart());
    CHECK(test, answered_for(many[0], 1, IO_STORED_DISK));
    CHECK(test, idle());
    CHECK(test, store_bench_restart());
    CHECK_EQ_U64(test, run_to_the_end(), MANY_ARTICLES);
    while (held < MANY_ARTICLES && stored(many[held], 1)) held++;
    CHECK_EQ_U64(test, held, MANY_ARTICLES);
    CHECK(test, updated(many[0], "New."));
    CHECK(test, looks(many[0], &shown));
}

static void t_only_a_text_pushed_out_and_then_replaced_unstored_is_lost(ctest_t *test) {
    static const beat lost = {.kind = BEAT_SHOWS, .version = 1, .text = "was not stored"};
    static const beat kept = {.kind = BEAT_SHOWS, .version = 1, .text = "Text 69."};
    uint32_t last = MANY_ARTICLES - 1u;
    uint32_t others = 1;
    CHECK(test, created_while_the_disk_refuses());
    CHECK(test, updated(many[0], "New."));
    CHECK(test, updated(many[last], "New."));
    CHECK(test, store_bench_restart());
    CHECK_EQ_U64(test, run_to_the_end(), MANY_ARTICLES + 1u);
    while (others < MANY_ARTICLES && stored(many[others], 1)) others++;
    CHECK_EQ_U64(test, others, MANY_ARTICLES);
    CHECK(test, stored(many[0], 2));
    CHECK(test, looks(many[0], &lost));
    CHECK(test, looks(many[last], &kept));
}

CTEST_SUITE("knowhow_store_story",
            {"a_version_saved_just_before_a_stop_is_shown_and_restored_later",
             t_a_version_saved_just_before_a_stop_is_shown_and_restored_later},
            {"quick_edits_before_a_stop_are_all_written_again", t_quick_edits_before_a_stop_are_all_written_again},
            {"a_failing_disk_stops_the_run_and_the_next_start_begins_again",
             t_a_failing_disk_stops_the_run_and_the_next_start_begins_again},
            {"stops_in_the_middle_of_a_run_lose_nothing", t_stops_in_the_middle_of_a_run_lose_nothing},
            {"an_edit_during_the_run_keeps_the_replaced_text", t_an_edit_during_the_run_keeps_the_replaced_text},
            {"a_second_answer_for_a_version_changes_nothing", t_a_second_answer_for_a_version_changes_nothing},
            {"one_start_writes_one_version_a_step_over_all_articles", t_one_start_writes_one_version_a_step_over_all_articles},
            {"current_texts_survive_when_the_held_ones_run_out_of_room",
             t_current_texts_survive_when_the_held_ones_run_out_of_room},
            {"more_current_texts_than_rows_are_all_stored_once_the_disk_works",
             t_more_current_texts_than_rows_are_all_stored_once_the_disk_works},
            {"only_a_text_pushed_out_and_then_replaced_unstored_is_lost",
             t_only_a_text_pushed_out_and_then_replaced_unstored_is_lost})

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/mod/explore/exploreplan/exploreplan_stories.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_story.h"

enum { STORY_NUMBERS = 4000, STORY_WAITS = 256, STORY_TICKS = 64, STORY_TABLE = 256, HOUR_S = 3600 };

enum { FIRST_SECOND = 1798131900, WHAT_TALLY = 1, WHAT_VERSION_TOLD = 11 };

typedef struct story_output {
    uint32_t length;
    uint16_t slot;
    bool waits;
    unsigned char bytes[EXPLOREPLAN_STORY_BYTES];
} story_output;

typedef struct story_teller {
    ctest_t *test;
    uint64_t last_number;
    uint64_t wrong_at;
    uint32_t outputs;
    uint32_t matched;
    uint32_t states;
    uint32_t fillers;
    bool has_matched;
} story_teller;

static exploreplan_test_run story_run;
static story_teller story_told;
static exploreplan_story_record story_record;
static exploreplan_book story_book;
static story_output story_outputs[STORY_WAITS];
static uint64_t story_seq[STORY_NUMBERS];
static char story_room[EXPLOREPLAN_STORY_LINE];

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t next_word(core_str_t *rest) {
    core_str_t first;
    (void)core_str_split_once(*rest, word(" "), &first, rest);
    return first;
}

static uint64_t number_of(core_str_t text) {
    uint64_t number = UINT64_MAX;
    return core_parse_u64(text, &number) ? number : UINT64_MAX;
}

static void expect(story_teller *teller, bool is_so) {
    if (!is_so && teller->wrong_at == 0) teller->wrong_at = teller->last_number;
}

static void keep_outputs(story_teller *teller) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; evtest_output(&story_run.kit.bench, index, &head, &payload); index++) {
        bool is_target = head.kind == exploreplan_test_kind(EXPLOREPLAN_BIND_TARGET);
        if (!is_target && head.kind != exploreplan_test_kind(EXPLOREPLAN_BIND_REFUSED)) continue;
        bool has_room = teller->outputs < STORY_WAITS && head.len <= EXPLOREPLAN_STORY_BYTES;
        expect(teller, has_room);
        if (!has_room) return;
        story_output *output = &story_outputs[teller->outputs];
        *output = (story_output){.length = head.len, .waits = true,
                                 .slot = is_target ? EXPLOREPLAN_BIND_TARGET : EXPLOREPLAN_BIND_REFUSED};
        memcpy(output->bytes, payload, head.len);
        teller->outputs++;
    }
}

static bool has_more_to_say(void) {
    const exploreplan_book *book = exploreplan_test_book(&story_run);
    if (exploreplan_stop_count(book) != 0) return true;
    for (uint32_t index = 0; index < EXPLOREPLAN_MAX_ROWS; index++) {
        if (book->rows[index].used != 0 && book->rows[index].dirty != 0) return true;
    }
    return false;
}

static void tick_after(story_teller *teller, int64_t seconds) {
    expect(teller, exploreplan_test_tick(&story_run, story_run.now_s + seconds) == EVTEST_OK);
    keep_outputs(teller);
}

static void hear_all(story_teller *teller) {
    for (uint32_t count = 0; count < STORY_TICKS && has_more_to_say(); count++) {
        tick_after(teller, exploreplan_test_book(&story_run)->wake_s);
    }
    expect(teller, !has_more_to_say());
}

static void expect_all_matched(story_teller *teller) {
    for (uint32_t index = 0; index < teller->outputs; index++) expect(teller, !story_outputs[index].waits);
    teller->outputs = 0;
    teller->has_matched = false;
}

static void give_real_number(exploreplan_story_record *record) {
    bool is_target = record->slot == EXPLOREPLAN_BIND_TARGET;
    size_t place = is_target ? offsetof(explore_target, told) : offsetof(explore_refused, about);
    uint64_t number = 0;
    memcpy(&number, record->bytes + place, sizeof number);
    if (number < STORY_NUMBERS) memcpy(record->bytes + place, &story_seq[number], sizeof number);
}

static void give_the_weight(exploreplan_story_record *record) {
    uint32_t weight = EXPLOREPLAN_DEFAULT_WEIGHT;
    if (record->slot == EXPLOREPLAN_BIND_TARGET) memcpy(record->bytes + offsetof(explore_target, weight), &weight, sizeof weight);
}

static void expect_output(story_teller *teller, exploreplan_story_record *record) {
    give_real_number(record);
    give_the_weight(record);
    teller->has_matched = true;
    for (uint32_t index = 0; index < teller->outputs; index++) {
        story_output *output = &story_outputs[index];
        if (!output->waits || output->slot != record->slot || output->length != record->length) continue;
        if (memcmp(output->bytes, record->bytes, record->length) != 0) continue;
        output->waits = false;
        teller->matched++;
        return;
    }
    expect(teller, false);
}

static bool refused_by_another(const exploreplan_story_record *record) {
    explore_refused refused;
    if (record->slot != EXPLOREPLAN_BIND_REFUSED) return false;
    memcpy(&refused, record->bytes, sizeof refused);
    return refused.what != WHAT_TALLY && refused.what != WHAT_VERSION_TOLD;
}

static void tell_record(story_teller *teller, core_str_t line) {
    exploreplan_story_record *record = &story_record;
    bool can_read = exploreplan_story_read(line, record) && record->number < STORY_NUMBERS;
    CHECK(teller->test, can_read);
    if (!can_read || record->slot == EXPLOREPLAN_STORY_ENTRIES || refused_by_another(record)) return;
    teller->last_number = record->number;
    if (record->slot == EXPLOREPLAN_BIND_TARGET || record->slot == EXPLOREPLAN_BIND_REFUSED) {
        expect_output(teller, record);
        return;
    }
    if (teller->has_matched) expect_all_matched(teller);
    tick_after(teller, 0);
    story_seq[record->number] = evtest_next_seq(&story_run.kit.bench);
    exploreplan_test_raw_args raw = {.payload = record->bytes, .len = record->length, .sec = story_run.now_s,
                                     .slot = record->slot};
    expect(teller, exploreplan_test_step_raw(&story_run, &raw) == EVTEST_OK);
    keep_outputs(teller);
    hear_all(teller);
}

static void tell_line(story_teller *teller, core_str_t line) {
    core_str_t block;
    core_str_t one;
    size_t many = exploreplan_story_repeats(line, &block);
    CHECK(teller->test, many > 0);
    if (many == 1) tell_record(teller, block);
    for (size_t place = 0; many > 1 && place < many; place++) {
        CHECK(teller->test, exploreplan_story_expand(block, place, story_room, &one));
        tell_record(teller, one);
    }
}

static void check_refold(ctest_t *test) {
    memcpy(&story_book, exploreplan_test_book(&story_run), sizeof story_book);
    CHECK_EQ_U64(test, evtest_kit_refold(&story_run.kit), EVTEST_OK);
    CHECK(test, memcmp(exploreplan_test_book(&story_run), &story_book, sizeof story_book) == 0);
}

static void make_the_table_small(story_teller *teller) {
    exploreplan_book *book = &story_run.state.book;
    check_refold(teller->test);
    for (uint32_t index = STORY_TABLE; index < EXPLOREPLAN_MAX_ROWS; index++) {
        exploreplan_row *row = &book->rows[index];
        CHECK_EQ_U64(teller->test, row->used, 0);
        row->pick.version = UINT64_MAX - index;
        row->pick.rank = EXPLOREPICK_LIVE;
        row->live = 1;
        row->used = 1;
        teller->fillers++;
    }
}

static void expect_dull(story_teller *teller, core_str_t rest) {
    uint64_t target = number_of(next_word(&rest));
    uint64_t version = number_of(next_word(&rest));
    uint64_t pieces = number_of(next_word(&rest));
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&story_run), version);
    expect(teller, row != NULL && row->target == target && row->pick.dull_pieces == pieces);
    bool is_dull = row != NULL && row->pick.dull_pieces >= EXPLOREPICK_DULL_PIECES;
    expect(teller, is_dull == core_str_eq(next_word(&rest), word("yes")));
}

static void tell_state(story_teller *teller, core_str_t rest) {
    core_str_t first = next_word(&rest);
    if (core_str_eq(first, word("rows"))) {
        uint32_t rows = exploreplan_row_count(exploreplan_test_book(&story_run)) - teller->fillers;
        expect(teller, rows == number_of(next_word(&rest)));
        teller->states++;
    } else if (core_str_eq(first, word("dull"))) {
        expect_dull(teller, rest);
        teller->states++;
    }
}

static void tell_other(story_teller *teller, core_str_t line) {
    core_str_t rest;
    (void)core_str_split_once(line, word(" "), NULL, &rest);
    if (core_str_starts_with(line, word("="))) {
        tell_state(teller, rest);
    } else if (core_str_starts_with(line, word("!"))) {
        make_the_table_small(teller);
    } else if (core_str_starts_with(line, word("+"))) {
        for (uint64_t hour = 0; hour < number_of(rest); hour++) tick_after(teller, HOUR_S);
        hear_all(teller);
    } else {
        tell_line(teller, line);
    }
}

static void tell(story_teller *teller, core_str_t stories) {
    while (stories.len > 0) {
        core_str_t line;
        (void)core_str_split_once(stories, word("\n"), &line, &stories);
        if (line.len != 0 && line.ptr[0] != '#') tell_other(teller, line);
    }
    expect_all_matched(teller);
}

static void tell_part(ctest_t *test, core_str_t stories, uint32_t records, uint32_t states) {
    story_told = (story_teller){.test = test};
    memset(story_seq, 0, sizeof story_seq);
    CHECK(test, exploreplan_test_open(&story_run));
    CHECK(test, exploreplan_test_start(&story_run, 1, FIRST_SECOND) == EVTEST_OK);
    tell(&story_told, stories);
    CHECK_EQ_U64(test, story_told.wrong_at, 0);
    CHECK_EQ_U64(test, story_told.matched, records);
    CHECK_EQ_U64(test, story_told.states, states);
}

static bool split_the_stories(core_str_t *first, core_str_t *last) {
    core_str_t all = {(const char *)exploreplan_stories, exploreplan_stories_len};
    return core_str_split_once(all, word("\n## 19."), first, last) && core_str_split_once(*last, word("\n"), NULL, last);
}

static void t_eighteen_stories_in_one_log(ctest_t *test) {
    core_str_t first;
    core_str_t last;
    CHECK(test, split_the_stories(&first, &last));
    tell_part(test, first, 301, 7);
}

static void t_a_program_so_old_that_nobody_knows_its_age(ctest_t *test) {
    core_str_t first;
    core_str_t last;
    CHECK(test, split_the_stories(&first, &last));
    tell_part(test, last, 136, 0);
    check_refold(test);
}

CTEST_SUITE("exploreplan_stories",
            {"eighteen_stories_in_one_log", t_eighteen_stories_in_one_log},
            {"a_program_so_old_that_nobody_knows_its_age", t_a_program_so_old_that_nobody_knows_its_age})

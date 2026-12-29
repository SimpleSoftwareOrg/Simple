#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/mod/explore/explorebook/explorebook_stories.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"
#include "lib/mod/explore/explorebook/tests/explorebook_story.h"

enum { STORY_NUMBERS = 4000, FIRST_SECOND = 1798131900, HOUR_S = 3600, WHAT_TALLY = 1, WHAT_VERSION_TOLD = 11 };

typedef struct story_teller {
    ctest_t *test;
    uint64_t last_number;
    uint64_t wrong_at;
    int64_t now_s;
    uint32_t next_output;
    uint32_t told;
    uint32_t states;
} story_teller;

static explorebook_test_run story_run;
static story_teller story_told;
static explorebook_story_record story_record;
static explorebook_book story_book;
static uint64_t story_seq[STORY_NUMBERS];
static unsigned char story_output[EXPLOREBOOK_STORY_BYTES];
static char story_room[EXPLOREBOOK_STORY_LINE];

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static void expect(story_teller *teller, bool is_so) {
    if (!is_so && teller->wrong_at == 0) teller->wrong_at = teller->last_number;
}

static bool next_output(story_teller *teller, ev_head *head, const unsigned char **payload) {
    while (evtest_output(&story_run.kit.bench, teller->next_output, head, payload)) {
        teller->next_output++;
        if (head->kind != explorebook_test_kind(EXPLOREBOOK_BIND_CLOCK_WAKE)) return true;
    }
    return false;
}

static void expect_all_told(story_teller *teller) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (teller->told != 0) expect(teller, !next_output(teller, &head, &payload));
}

static void give_real_numbers(explorebook_story_record *record) {
    static const char *const names[] = {"find", "checked", "case_number", "said", "before", "about"};
    size_t count = record->slot == EXPLOREBOOK_BIND_REFUSED ? 6 : 5;
    for (size_t index = 0; index < count; index++) {
        uint64_t number = 0;
        const ev_field *field = explorebook_story_field(record->entry, names[index]);
        if (field == NULL || field->scalar != EV_U64) continue;
        memcpy(&number, record->bytes + field->offset, sizeof number);
        if (number < STORY_NUMBERS) memcpy(record->bytes + field->offset, &story_seq[number], sizeof number);
    }
}

static bool said_by_the_book(const explorebook_story_record *record) {
    static const bool only_the_book[EXPLOREBOOK_STORY_ENTRIES] = {
        [EXPLOREBOOK_BIND_CASE_OPENED] = true, [EXPLOREBOOK_BIND_CASE_SEEN] = true,
        [EXPLOREBOOK_BIND_RULE_CHANGED] = true, [EXPLOREBOOK_BIND_PAUSED] = true, [EXPLOREBOOK_BIND_REFUSED] = true};
    explore_case_closed closed;
    if (record->slot != EXPLOREBOOK_BIND_CASE_CLOSED) return only_the_book[record->slot];
    memcpy(&closed, record->bytes, sizeof closed);
    return closed.said != 0;
}

static bool refused_by_another(const explorebook_story_record *record) {
    explore_refused refused;
    if (record->slot != EXPLOREBOOK_BIND_REFUSED) return false;
    memcpy(&refused, record->bytes, sizeof refused);
    return refused.what == WHAT_TALLY || refused.what == WHAT_VERSION_TOLD;
}

static void forget_the_time(uint16_t slot, unsigned char *bytes) {
    if (slot == EXPLOREBOOK_BIND_CASE_OPENED) memset(bytes + offsetof(explore_case_opened, found_us), 0, sizeof(int64_t));
}

static void expect_output(story_teller *teller, explorebook_story_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    bool is_there = next_output(teller, &head, &payload);
    expect(teller, is_there);
    if (!is_there) return;
    story_seq[record->number] = head.seq;
    expect(teller, head.kind == explorebook_test_kind(record->slot) && head.len == record->length);
    if (head.len != record->length) return;
    memcpy(story_output, payload, head.len);
    forget_the_time(record->slot, story_output);
    forget_the_time(record->slot, record->bytes);
    expect(teller, memcmp(story_output, record->bytes, head.len) == 0);
}

static void tell_record(story_teller *teller, core_str_t line) {
    explorebook_story_record *record = &story_record;
    bool can_read = explorebook_story_read(line, record) && record->number < STORY_NUMBERS;
    CHECK(teller->test, can_read);
    if (!can_read || record->slot == EXPLOREBOOK_STORY_ENTRIES || refused_by_another(record)) return;
    give_real_numbers(record);
    if (said_by_the_book(record)) {
        teller->last_number = record->number;
        expect_output(teller, record);
        return;
    }
    expect_all_told(teller);
    teller->last_number = record->number;
    story_seq[record->number] = evtest_next_seq(&story_run.kit.bench);
    teller->now_s++;
    teller->told++;
    teller->next_output = 0;
    explorebook_test_raw_args raw = {.payload = record->bytes, .len = record->length, .sec = teller->now_s,
                                     .slot = record->slot};
    expect(teller, explorebook_test_step_raw(&story_run, &raw) == EVTEST_OK);
}

static void tell_line(story_teller *teller, core_str_t line) {
    core_str_t block;
    core_str_t one;
    size_t many = explorebook_story_repeats(line, &block);
    CHECK(teller->test, many > 0);
    if (many == 1) tell_record(teller, block);
    for (size_t place = 0; many > 1 && place < many; place++) {
        CHECK(teller->test, explorebook_story_expand(block, place, story_room, &one));
        tell_record(teller, one);
    }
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

typedef bool (*holds_number)(const explorebook_book *book, uint64_t seq);

static bool holds_case(const explorebook_book *book, uint64_t seq) {
    return explorebook_find_open_case(book, seq) != NULL;
}

static bool holds_wait(const explorebook_book *book, uint64_t seq) {
    return explorebook_find_wait_by_find(book, seq) != NULL;
}

static uint32_t expect_numbers(story_teller *teller, core_str_t list, holds_number holds) {
    const explorebook_book *book = explorebook_test_book(&story_run);
    uint32_t count = 0;
    while (list.len > 0 && !core_str_eq(list, word("-"))) {
        core_str_t part;
        core_str_t first;
        core_str_t last;
        (void)core_str_split_once(list, word(","), &part, &list);
        if (!core_str_split_once(part, word("-"), &first, &last)) last = first;
        for (uint64_t number = number_of(first); number < STORY_NUMBERS && number <= number_of(last); number++) {
            expect(teller, holds(book, story_seq[number]));
            count++;
        }
    }
    return count;
}

static bool holds_pause(const explorebook_book *book, core_str_t target, core_str_t why) {
    bool by_person = core_str_eq(why, word("person"));
    if (core_str_eq(target, word("all"))) return by_person ? book->all_off != 0 : book->limit_paused != 0;
    const explorebook_target_row *row = explorebook_find_target(book, (uint32_t)number_of(target));
    if (row == NULL) return false;
    return by_person ? row->person_paused != 0 : row->sim_paused != 0;
}

static void expect_pauses(story_teller *teller, core_str_t list) {
    const explorebook_book *book = explorebook_test_book(&story_run);
    uint32_t held = (uint32_t)book->all_off + book->limit_paused;
    uint32_t listed = 0;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_TARGETS; index++) {
        held += (uint32_t)book->targets[index].person_paused + book->targets[index].sim_paused;
    }
    while (list.len > 0 && !core_str_eq(list, word("-"))) {
        core_str_t part;
        core_str_t target;
        core_str_t why;
        (void)core_str_split_once(list, word(","), &part, &list);
        (void)core_str_split_once(part, word(":"), &target, &why);
        expect(teller, holds_pause(book, target, why));
        listed++;
    }
    expect(teller, held == listed);
}

static void expect_open(story_teller *teller, core_str_t rest) {
    const explorebook_book *book = explorebook_test_book(&story_run);
    uint32_t cases = 0;
    uint32_t waits = 0;
    core_str_t count;
    core_str_t limit;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_CASES; index++) cases += book->cases[index].used;
    for (uint32_t index = 0; index < EXPLOREBOOK_MAX_WAITS; index++) waits += book->waits[index].used;
    expect(teller, expect_numbers(teller, next_word(&rest), holds_case) == cases);
    expect(teller, core_str_eq(next_word(&rest), word("count")));
    (void)core_str_split_once(next_word(&rest), word("/"), &count, &limit);
    expect(teller, number_of(count) == book->cases_since_limit && number_of(limit) == book->limit);
    expect(teller, core_str_eq(next_word(&rest), word("holds")));
    expect_pauses(teller, next_word(&rest));
    expect(teller, core_str_eq(next_word(&rest), word("waits")));
    expect(teller, expect_numbers(teller, next_word(&rest), holds_wait) == waits);
}

static const explorebook_rule_row *rule_told(core_str_t *rest) {
    explorebook_rule_ref ref = {.rule_part = number_of(next_word(rest))};
    ref.rule_number = (uint16_t)number_of(next_word(rest));
    ref.rule_family = (uint8_t)number_of(next_word(rest));
    ref.target = (uint32_t)number_of(next_word(rest));
    return explorebook_find_rule(explorebook_test_book(&story_run), &ref);
}

static void expect_rule(story_teller *teller, core_str_t rest) {
    static const char *const states[] = {"", "trial", "waits", "live", "off"};
    const explorebook_rule_row *rule = rule_told(&rest);
    bool is_there = rule != NULL && rule->state <= EXPLORE_STATE_OFF;
    expect(teller, is_there && core_str_eq(next_word(&rest), word(states[rule->state])));
    expect(teller, is_there && rule->good_judged == number_of(next_word(&rest)));
}

static void expect_words(story_teller *teller, core_str_t rest) {
    const explorebook_rule_row *rule = rule_told(&rest);
    uint64_t number = number_of(next_word(&rest));
    expect(teller, rule != NULL && number < STORY_NUMBERS && rule->named_seq == story_seq[number]);
}

static void expect_known(story_teller *teller, core_str_t rest) {
    bool knows = explorebook_find_cause(explorebook_test_book(&story_run), number_of(next_word(&rest))) != NULL;
    expect(teller, knows == core_str_eq(next_word(&rest), word("yes")));
}

static void tell_state(story_teller *teller, core_str_t rest) {
    core_str_t first = next_word(&rest);
    teller->states++;
    if (core_str_eq(first, word("open"))) expect_open(teller, rest);
    else if (core_str_eq(first, word("rule"))) expect_rule(teller, rest);
    else if (core_str_eq(first, word("words"))) expect_words(teller, rest);
    else if (core_str_eq(first, word("knows"))) expect_known(teller, rest);
    else teller->states--;
}

static void tell(story_teller *teller, core_str_t stories) {
    while (stories.len > 0) {
        core_str_t line;
        core_str_t rest;
        (void)core_str_split_once(stories, word("\n"), &line, &stories);
        if (line.len == 0 || line.ptr[0] == '#' || line.ptr[0] == '!') continue;
        (void)core_str_split_once(line, word(" "), NULL, &rest);
        if (core_str_starts_with(line, word("="))) tell_state(teller, rest);
        else if (core_str_starts_with(line, word("+"))) teller->now_s += (int64_t)number_of(rest) * HOUR_S;
        else tell_line(teller, line);
    }
    expect_all_told(teller);
}

static void begin(ctest_t *test) {
    story_told = (story_teller){.test = test, .now_s = FIRST_SECOND};
    memset(story_seq, 0, sizeof story_seq);
    CHECK(test, explorebook_test_open(&story_run));
    CHECK(test, explorebook_test_start(&story_run, 1, story_told.now_s) == EVTEST_OK);
}

static void check_refold(ctest_t *test) {
    memcpy(&story_book, explorebook_test_book(&story_run), sizeof story_book);
    CHECK_EQ_U64(test, evtest_kit_refold(&story_run.kit), EVTEST_OK);
    CHECK(test, memcmp(explorebook_test_book(&story_run), &story_book, sizeof story_book) == 0);
}

static void tell_part(ctest_t *test, core_str_t stories, uint32_t states) {
    begin(test);
    tell(&story_told, stories);
    CHECK_EQ_U64(test, story_told.wrong_at, 0);
    CHECK_EQ_U64(test, story_told.states, states);
    check_refold(test);
}

static bool split_the_stories(core_str_t *first, core_str_t *last) {
    core_str_t all = {(const char *)explorebook_stories, explorebook_stories_len};
    return core_str_split_once(all, word("\n## 19."), first, last) && core_str_split_once(*last, word("\n"), NULL, last);
}

static void t_eighteen_stories_in_one_log(ctest_t *test) {
    core_str_t first;
    core_str_t last;
    CHECK(test, split_the_stories(&first, &last));
    tell_part(test, first, 52);
}

static void t_a_program_so_old_that_nobody_knows_its_age(ctest_t *test) {
    core_str_t first;
    core_str_t last;
    CHECK(test, split_the_stories(&first, &last));
    tell_part(test, last, 3);
}

CTEST_SUITE("explorebook_stories",
            {"eighteen_stories_in_one_log", t_eighteen_stories_in_one_log},
            {"a_program_so_old_that_nobody_knows_its_age", t_a_program_so_old_that_nobody_knows_its_age})

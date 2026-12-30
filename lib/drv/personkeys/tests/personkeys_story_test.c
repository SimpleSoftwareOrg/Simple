#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { ROWS = 4, OWNERS = 2, LINES_MOST = 32, WANTED = 2, ASKED_ABOUT = 3, NO_LIMIT = 1000 };

typedef enum { LINE_ROW = 1, LINE_OWNERS, LINE_ASKED, LINE_WITHDRAWN } story_kind;

typedef struct story_row {
    personkeys_mark mark;
    personkeys_kit_text address;
    personkeys_kit_text name;
    bool owner;
} story_row;

typedef struct story_line {
    story_kind kind;
    size_t row;
    story_row put;
    personkeys_mark marks[OWNERS];
} story_line;

typedef struct story_state {
    story_row rows[ROWS];
    personkeys_mark owners[OWNERS];
    personkeys_mark question;
    bool question_open;
} story_state;

static const char *const addresses[ROWS] = {"ada@club.example", "ben@club.example", "cy@club.example", "di@club.example"};
static const char *const names[ROWS] = {"Ada Example", "Ben Example", "Cy Example", "Di Example"};

static story_line lines[LINES_MOST];
static size_t line_count;
static size_t line_limit;
static size_t old_lines;
static story_state state;
static bool stopped;

static bool same_mark(const personkeys_mark *left, const personkeys_mark *right) {
    return left->number == right->number && memcmp(left->digest, right->digest, sizeof left->digest) == 0;
}

static bool on_the_list(const personkeys_mark *mark) {
    return same_mark(mark, &state.owners[0]) || same_mark(mark, &state.owners[1]);
}

static void fold_owners(const story_line *line) {
    memcpy(state.owners, line->marks, sizeof state.owners);
    for (size_t row = 0; row < ROWS; row++) {
        const personkeys_mark *mark = &state.rows[row].mark;
        if (mark->number == state.owners[0].number && !on_the_list(mark)) state.rows[row].owner = false;
    }
}

static void fold(const story_line *line) {
    if (line->kind == LINE_ROW) {
        bool owner = state.rows[line->row].owner || line->put.owner;
        state.rows[line->row] = line->put;
        state.rows[line->row].owner = owner;
    }
    if (line->kind == LINE_OWNERS) fold_owners(line);
    if (line->kind == LINE_ASKED) state.question = line->marks[0];
    if (line->kind == LINE_ASKED || line->kind == LINE_WITHDRAWN) state.question_open = line->kind == LINE_ASKED;
}

static void write_line(const story_line *line) {
    if (stopped) return;
    lines[line_count] = *line;
    fold(line);
    line_count++;
    stopped = line_count == line_limit;
}

static bool mark_of(size_t row, personkeys_mark *mark) {
    personkeys_marks marks;
    personkeys_rc result = personkeys_digests(personkeys_kit_store(), core_str_from_cstr(addresses[row]), &marks);
    *mark = marks.mark[0];
    if (result != PERSONKEYS_OK) stopped = true;
    return result == PERSONKEYS_OK;
}

static personkeys_owner key_of(size_t row) {
    return row + 1u < ROWS ? personkeys_kit_person((row & UINT8_MAX) + 1u) : personkeys_kit_invitation(1);
}

static void write_row(size_t row, bool owner) {
    static story_line line;
    line = (story_line){.kind = LINE_ROW, .row = row, .put = {.owner = owner}};
    if (stopped || !mark_of(row, &line.put.mark)) return;
    if (personkeys_kit_seal(key_of(row), PERSONSEAL_ADDRESS, addresses[row], &line.put.address) != PERSONKEYS_OK) stopped = true;
    if (personkeys_kit_seal(key_of(row), PERSONSEAL_NAME, names[row], &line.put.name) != PERSONKEYS_OK) stopped = true;
    write_line(&line);
}

static void write_owners(void) {
    static story_line line;
    line = (story_line){.kind = LINE_OWNERS};
    if (stopped || !mark_of(0, &line.marks[0]) || !mark_of(1, &line.marks[1])) return;
    write_line(&line);
}

static void write_question(void) {
    static story_line line;
    line = (story_line){.kind = LINE_ASKED};
    if (stopped || !mark_of(ASKED_ABOUT, &line.marks[0])) return;
    write_line(&line);
}

static void old_story(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    memset(&state, 0, sizeof state);
    line_count = 0;
    line_limit = NO_LIMIT;
    stopped = false;
    write_owners();
    for (size_t row = 0; row < ROWS; row++) {
        CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), key_of(row), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
        write_row(row, row < OWNERS);
    }
    write_question();
    old_lines = line_count;
    CHECK(test, !stopped && old_lines == ROWS + 2u);
}

static void ask_again(uint16_t number) {
    static const story_line withdrawn = {.kind = LINE_WITHDRAWN};
    if (state.question_open && state.question.number != number) write_line(&withdrawn);
    if (!state.question_open) write_question();
}

static bool second_key(personkeys_mark *newest) {
    if (!mark_of(0, newest)) return false;
    if (newest->number == WANTED) return true;
    if (personkeys_digest_begin(personkeys_kit_store(), WANTED) != PERSONKEYS_OK) stopped = true;
    return !stopped && mark_of(0, newest);
}

static void change_the_key(void) {
    personkeys_mark newest;
    if (!second_key(&newest)) return;
    for (size_t row = 0; row < ROWS; row++) {
        if (state.rows[row].mark.number != newest.number) write_row(row, false);
    }
    ask_again(newest.number);
    if (state.owners[0].number != newest.number) write_owners();
    if (!stopped && personkeys_digest_end(personkeys_kit_store()) != PERSONKEYS_OK) stopped = true;
}

static void start_again(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (size_t index = 0; index < line_count; index++) fold(&lines[index]);
    line_limit = NO_LIMIT;
    stopped = false;
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
}

static bool found_by_address(size_t row) {
    personkeys_marks marks;
    core_str_t address = core_str_from_cstr(addresses[row]);
    if (personkeys_digests(personkeys_kit_store(), address, &marks) != PERSONKEYS_OK) return false;
    bool found = false;
    for (size_t index = 0; index < marks.count; index++) found = same_mark(&marks.mark[index], &state.rows[row].mark) || found;
    return found;
}

static bool is_an_owner(size_t row) {
    personkeys_marks marks;
    core_str_t address = core_str_from_cstr(addresses[row]);
    if (personkeys_digests(personkeys_kit_store(), address, &marks) != PERSONKEYS_OK) return false;
    bool owner = false;
    for (size_t index = 0; index < marks.count; index++) owner = on_the_list(&marks.mark[index]) || owner;
    return owner;
}

static void check_nobody_lost(ctest_t *test) {
    for (size_t row = 0; row < ROWS; row++) {
        CHECK(test, is_an_owner(row) == (row < OWNERS));
        CHECK(test, found_by_address(row) && state.rows[row].owner == (row < OWNERS));
        CHECK(test, personkeys_kit_reads(&state.rows[row].address, addresses[row]));
        CHECK(test, personkeys_kit_reads(&state.rows[row].name, names[row]));
    }
}

static size_t lines_of(story_kind kind, size_t row) {
    size_t count = 0;
    for (size_t index = old_lines; index < line_count; index++) {
        if (lines[index].kind == kind && lines[index].row == row) count++;
    }
    return count;
}

static void check_new_lines(ctest_t *test) {
    for (size_t row = 0; row < ROWS; row++) {
        CHECK(test, state.rows[row].mark.number == WANTED);
        CHECK_EQ_U64(test, lines_of(LINE_ROW, row), 1);
    }
    CHECK_EQ_U64(test, state.owners[0].number, WANTED);
    CHECK_EQ_U64(test, lines_of(LINE_OWNERS, 0), 1);
    CHECK_EQ_U64(test, lines_of(LINE_WITHDRAWN, 0), 1);
    CHECK_EQ_U64(test, lines_of(LINE_ASKED, 0), 1);
}

static void check_changed(ctest_t *test) {
    personkeys_marks marks;
    core_str_t asked = core_str_from_cstr(addresses[ASKED_ABOUT]);
    check_nobody_lost(test);
    check_new_lines(test);
    CHECK_EQ_I64(test, personkeys_digests(personkeys_kit_store(), asked, &marks), PERSONKEYS_OK);
    CHECK(test, marks.count == 1u && marks.mark[0].number == WANTED);
    CHECK(test, state.question_open && same_mark(&state.question, &marks.mark[0]));
}

static void t_clean(ctest_t *test) {
    old_story(test);
    check_nobody_lost(test);
    change_the_key();
    CHECK(test, !stopped);
    check_changed(test);
    start_again(test);
    change_the_key();
    check_changed(test);
}

static void crash(ctest_t *test, uint64_t step, size_t events) {
    if (step > 0u) CHECK(test, personkeys_kit_fault(SIMFS_FAULT_DIE, step));
    line_limit = events > 0u ? line_count + events : NO_LIMIT;
    change_the_key();
    start_again(test);
    check_nobody_lost(test);
}

static void t_crashes(ctest_t *test) {
    enum { FILE_STEPS = 12, EVENTS = ROWS + 3 };
    for (size_t first = 1; first <= FILE_STEPS + EVENTS; first++) {
        for (size_t second = 1; second <= FILE_STEPS + EVENTS; second++) {
            old_story(test);
            crash(test, first <= FILE_STEPS ? first : 0u, first <= FILE_STEPS ? 0u : first - FILE_STEPS);
            crash(test, second <= FILE_STEPS ? second : 0u, second <= FILE_STEPS ? 0u : second - FILE_STEPS);
            change_the_key();
            check_changed(test);
        }
    }
}

static void t_question(ctest_t *test) {
    old_story(test);
    personkeys_mark before = state.question;
    line_limit = line_count + ROWS + 1u;
    change_the_key();
    CHECK(test, stopped && lines_of(LINE_WITHDRAWN, 0) == 1u && lines_of(LINE_ASKED, 0) == 0u);
    start_again(test);
    change_the_key();
    CHECK(test, state.question_open && !same_mark(&state.question, &before));
    check_changed(test);
}

CTEST_SUITE("personkeys_story", {"a_change_of_the_digest_key_loses_nobody", t_clean},
            {"a_crash_after_every_step_and_event_loses_nobody", t_crashes},
            {"a_question_of_kind_5_is_asked_again", t_question})

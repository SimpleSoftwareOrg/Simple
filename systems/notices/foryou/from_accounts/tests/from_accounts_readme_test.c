#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/notices/foryou/from_accounts/from_accounts_readme.h"
#include "systems/notices/foryou/from_accounts/tests/from_accounts_kit.h"

enum { FACT_ROWS = 13, PLACE_ROWS = 32, NUMBER_COUNT = 9, CELL_MOST = 7, PLACE_CELLS = 3, TEXT_ROOM = 640, TEST_TIME = 1900190800 };

typedef enum { CELL_FACT, CELL_NOTICE, CELL_CAUSE, CELL_TITLE, CELL_WORDS, CELL_CHOICES, CELL_ENDS } fact_cell;
typedef enum { CELL_PLACE, CELL_WHEN, CELL_EXACT } place_cell;

typedef enum {
    CHANGE_NONE,
    CHANGE_WINDOW,
    CHANGE_GROUP,
    CHANGE_NOW,
    CHANGE_GUESSED,
    CHANGE_WAITING,
    CHANGE_NO_FORECAST,
    CHANGE_NO_GOAL,
    CHANGE_NO_END,
    CHANGE_NO_SUM,
    CHANGE_NO_WAITING
} sample_change;

typedef struct fact_row {
    const char *label;
    from_accounts_state state;
    emptyrule_verdict verdict;
    uint16_t over_kind;
    size_t end_row;
} fact_row;

typedef struct place_row {
    const char *mark;
    const char *when;
    sample_change change;
    uint32_t value;
} place_row;

typedef struct sample_number {
    const char *mark;
    uint64_t value;
} sample_number;

typedef struct seen_event {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint16_t kind;
    bool raised;
    notice_raise raise;
    notice_texts texts;
} seen_event;

static const fact_row fact_rows[FACT_ROWS] = {
    {"`too_fast`", FROM_ACCOUNTS_TOO_FAST, EMPTYRULE_CANNOT_TELL, 0, 2},
    {"`too_slowly`", FROM_ACCOUNTS_TOO_SLOWLY, EMPTYRULE_CANNOT_TELL, 0, 3},
    {"`pace_ok` (was too fast)", FROM_ACCOUNTS_PACE_OK, EMPTYRULE_CANNOT_TELL, NOTICE_KIND_LIMIT_USED_TOO_FAST, 0},
    {"`pace_ok` (was too slow)", FROM_ACCOUNTS_PACE_OK, EMPTYRULE_CANNOT_TELL, NOTICE_KIND_LIMIT_USED_TOO_SLOWLY, 0},
    {"`used_up`", FROM_ACCOUNTS_USED_UP, EMPTYRULE_CANNOT_TELL, 0, 5},
    {"`back`", FROM_ACCOUNTS_BACK, EMPTYRULE_CANNOT_TELL, 0, 0},
    {"`empty_early` (`may`)", FROM_ACCOUNTS_EMPTY_EARLY, EMPTYRULE_MAY_BE_EMPTY, 0, 8},
    {"`empty_early` (`will`)", FROM_ACCOUNTS_EMPTY_EARLY, EMPTYRULE_WILL_BE_EMPTY, 0, 8},
    {"`empty_early` (`enough`)", FROM_ACCOUNTS_EMPTY_EARLY, EMPTYRULE_ENOUGH, 0, 0},
    {"`reset_unused`", FROM_ACCOUNTS_RESET_UNUSED, EMPTYRULE_CANNOT_TELL, 0, 10},
    {"`reset_gone`", FROM_ACCOUNTS_RESET_GONE, EMPTYRULE_CANNOT_TELL, 0, 0},
    {"`money_limit`", FROM_ACCOUNTS_MONEY_LIMIT, EMPTYRULE_CANNOT_TELL, 0, 12},
    {"`money_open`", FROM_ACCOUNTS_MONEY_OPEN, EMPTYRULE_CANNOT_TELL, 0, 0},
};

static const place_row place_rows[PLACE_ROWS] = {
    {"`<win>`", "window 2", CHANGE_NONE, 0},
    {"`<win>`", "window 1", CHANGE_WINDOW, 1},
    {"`<win>`", "window 0", CHANGE_WINDOW, 0},
    {"`<win>`", "any other window", CHANGE_WINDOW, 9},
    {"`<grp>`", "a group", CHANGE_NONE, 0},
    {"`<grp>`", "group 0", CHANGE_GROUP, 0},
    {"`<limit>`", "a group", CHANGE_NONE, 0},
    {"`<limit>`", "group 0", CHANGE_GROUP, 0},
    {"`<forecast>`", "known", CHANGE_NONE, 0},
    {"`<forecast>`", "not known", CHANGE_NO_FORECAST, 0},
    {"`<goal>`", "known", CHANGE_NONE, 0},
    {"`<goal>`", "not known", CHANGE_NO_GOAL, 0},
    {"`<slow_down>`", "end known", CHANGE_NONE, 0},
    {"`<slow_down>`", "end not known", CHANGE_NO_END, 0},
    {"`<wait_end>`", "end known", CHANGE_NONE, 0},
    {"`<wait_end>`", "end not known", CHANGE_NO_END, 0},
    {"`<return>`", "end known, `now_s` before it or 0", CHANGE_NONE, 0},
    {"`<return>`", "end known, `now_s` at it or later", CHANGE_NOW, TEST_TIME},
    {"`<return>`", "end not known", CHANGE_NO_END, 0},
    {"`<fit>`", "sum known", CHANGE_NONE, 0},
    {"`<fit>`", "sum is `UINT64_MAX`", CHANGE_NO_SUM, 0},
    {"`<guessed>`", "none", CHANGE_NONE, 0},
    {"`<guessed>`", "1", CHANGE_GUESSED, 1},
    {"`<guessed>`", "2 or more", CHANGE_GUESSED, 2},
    {"`<reset>`", "end known", CHANGE_NONE, 0},
    {"`<reset>`", "end not known", CHANGE_NO_END, 0},
    {"`<ends>`", "end known", CHANGE_NONE, 0},
    {"`<ends>`", "end not known", CHANGE_NO_END, 0},
    {"`<holds>`", "2 or more", CHANGE_NONE, 0},
    {"`<holds>`", "1", CHANGE_WAITING, 1},
    {"`<holds>`", "0", CHANGE_WAITING, 0},
    {"`<holds>`", "not known", CHANGE_NO_WAITING, 0},
};

typedef struct readme_table {
    const char *heading;
    core_str_t (*cells)[CELL_MOST];
    size_t rows;
    size_t count;
} readme_table;

static char text_room[TEXT_ROOM];
static char other_room[TEXT_ROOM];
static core_buf_t text_buf;
static core_str_t fact_cells[FACT_ROWS][CELL_MOST];
static core_str_t place_cells[PLACE_ROWS][CELL_MOST];
static from_accounts_fact sample;
static from_accounts_out out_buf;
static seen_event seen;
static seen_event ended;

static void put_text(const char *text) {
    core_buf_put_str(&text_buf, core_str_from_cstr(text));
}

static void start_text(ctest_t *test) {
    CHECK(test, core_buf_init(&text_buf, text_room, sizeof text_room));
}

static bool cell_is(core_str_t cell, const char *want) {
    return core_str_eq(cell, core_str_from_cstr(want));
}

static core_str_t next_line(core_str_t *rest) {
    core_str_t line;
    core_str_t tail;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &line, &tail)) {
        line = *rest;
        *rest = (core_str_t){"", 0};
        return line;
    }
    *rest = tail;
    return line;
}

static void cut_cells(ctest_t *test, core_str_t line, core_str_t *cells, size_t count) {
    core_str_t bar = core_str_from_cstr(" | ");
    bool framed = line.len > 4 && core_str_starts_with(line, core_str_from_cstr("| ")) && memcmp(line.ptr + line.len - 2, " |", 2) == 0;
    CHECK(test, framed);
    core_str_t rest = framed ? (core_str_t){line.ptr + 2, line.len - 4} : (core_str_t){"", 0};
    for (size_t index = 0; index + 1 < count; index++) {
        core_str_t tail;
        CHECK(test, core_str_split_once(rest, bar, &cells[index], &tail));
        rest = tail;
    }
    CHECK_EQ_U64(test, core_str_find(rest, bar), CORE_NPOS);
    cells[count - 1] = rest;
}

static void read_table(ctest_t *test, const readme_table *table) {
    core_str_t readme = {(const char *)from_accounts_readme, from_accounts_readme_len};
    core_str_t head;
    core_str_t rest;
    CHECK(test, core_str_split_once(readme, core_str_from_cstr(table->heading), &head, &rest));
    next_line(&rest);
    next_line(&rest);
    for (size_t index = 0; index < table->rows; index++) cut_cells(test, next_line(&rest), table->cells[index], table->count);
    CHECK_EQ_U64(test, next_line(&rest).len, 0);
}

static void read_tables(ctest_t *test) {
    read_table(test, &(readme_table){"\n## Table\n\n", fact_cells, FACT_ROWS, CELL_MOST});
    read_table(test, &(readme_table){"\n## Places in the words\n\n", place_cells, PLACE_ROWS, PLACE_CELLS});
}

static core_str_t inner_text(core_str_t cell) {
    if (cell_is(cell, "-")) return (core_str_t){"", 0};
    if (cell.len < 2 || cell.ptr[0] != '`' || cell.ptr[cell.len - 1] != '`') return cell;
    return (core_str_t){cell.ptr + 1, cell.len - 2};
}

static void replace_mark(ctest_t *test, core_str_t mark, core_str_t value) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(core_buf_str(&text_buf), mark, &head, &tail)) return;
    core_buf_t other;
    CHECK(test, core_buf_init(&other, other_room, sizeof other_room));
    core_buf_put_str(&other, head);
    core_buf_put_str(&other, value);
    core_buf_put_str(&other, tail);
    CHECK(test, !core_buf_overflow(&other));
    start_text(test);
    core_buf_put_str(&text_buf, core_buf_str(&other));
}

static void replace_numbers(ctest_t *test) {
    const sample_number numbers[NUMBER_COUNT] = {
        {"<account>", sample.account}, {"<group>", sample.group}, {"<window>", sample.window},
        {"<forecast_permille>", sample.forecast_permille}, {"<goal_permille>", sample.goal_permille},
        {"<fits_ppm>", sample.empty.fits_ppm}, {"<needed_ppm>", sample.empty.needed_ppm},
        {"<pieces>", sample.empty.guessed}, {"<waiting>", sample.holds_up},
    };
    for (size_t index = 0; index < NUMBER_COUNT; index++) {
        char digits[24];
        core_buf_t value;
        CHECK(test, core_buf_init(&value, digits, sizeof digits));
        core_buf_put_u64(&value, numbers[index].value);
        replace_mark(test, core_str_from_cstr(numbers[index].mark), core_buf_str(&value));
    }
}

static void expand_cell(ctest_t *test, core_str_t cell, size_t chosen) {
    start_text(test);
    core_buf_put_str(&text_buf, inner_text(cell));
    replace_mark(test, inner_text(place_cells[chosen][CELL_PLACE]), inner_text(place_cells[chosen][CELL_EXACT]));
    for (size_t index = 0; index < PLACE_ROWS; index++) {
        replace_mark(test, inner_text(place_cells[index][CELL_PLACE]), inner_text(place_cells[index][CELL_EXACT]));
    }
    replace_numbers(test);
    CHECK(test, !core_buf_overflow(&text_buf));
}

static void check_part(ctest_t *test, ev_bytes part) {
    core_str_t want = core_buf_str(&text_buf);
    CHECK_EQ_U64(test, part.len, want.len);
    CHECK(test, part.len == want.len && (want.len == 0 || memcmp(part.bytes, want.ptr, want.len) == 0));
}

static void set_sample(const fact_row *row) {
    bool has_end = row->state != FROM_ACCOUNTS_MONEY_LIMIT;
    sample = (from_accounts_fact){
        .account = 2, .source = 10, .owner = 7, .window = FROM_ACCOUNTS_WINDOW_WEEK, .group = 3,
        .source_system = 8, .over_kind = row->over_kind, .state = row->state,
        .forecast_known = true, .forecast_permille = 1200, .goal_known = true, .goal_permille = 900,
        .until_known = has_end, .until_s = has_end ? TEST_TIME : 0, .now_s = TEST_TIME - 3600,
        .holds_up_known = true, .holds_up = 4, .is_longest_window = true, .account_answered = true,
        .empty = {.verdict = row->verdict, .fits_ppm = 400000, .needed_ppm = 600000, .reset = {true, (int64_t)TEST_TIME * 1000}},
    };
}

static void change_number(const place_row *row) {
    if (row->change == CHANGE_WINDOW) sample.window = row->value;
    if (row->change == CHANGE_GROUP) sample.group = row->value;
    if (row->change == CHANGE_NOW) sample.now_s = row->value;
    if (row->change == CHANGE_GUESSED) sample.empty.guessed = row->value;
    if (row->change == CHANGE_WAITING) sample.holds_up = row->value;
}

static void take_away(const place_row *row) {
    if (row->change == CHANGE_NO_FORECAST) sample.forecast_known = false;
    if (row->change == CHANGE_NO_GOAL) sample.goal_known = false;
    if (row->change == CHANGE_NO_SUM) sample.empty.needed_ppm = UINT64_MAX;
    if (row->change == CHANGE_NO_WAITING) sample.holds_up_known = false;
    if (row->change != CHANGE_NO_END) return;
    sample.until_known = false;
    sample.until_s = 0;
    sample.empty.reset = (emptyrule_time){false, 0};
}

static void make_event(ctest_t *test, seen_event *event) {
    memset(event, 0, sizeof *event);
    CHECK_EQ_I64(test, from_accounts_make(&sample, &out_buf), FROM_ACCOUNTS_OK);
    event->raised = out_buf.event == FROM_ACCOUNTS_EVENT_RAISE;
    if (event->raised) {
        CHECK(test, from_accounts_kit_read_raise(&out_buf, &event->raise, &event->texts));
        memcpy(event->subject, event->raise.subject, sizeof event->subject);
        event->kind = event->raise.kind;
        return;
    }
    notice_over over = {0};
    CHECK(test, from_accounts_kit_read_over(&out_buf, &over));
    memcpy(event->subject, over.subject, sizeof event->subject);
    event->kind = over.kind;
}

static void check_notice_and_cause(ctest_t *test, const core_str_t *cells) {
    static const uint8_t window_cause[NOTICE_SUBJECT_BYTES] = {2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0};
    static const uint8_t plain_cause[NOTICE_SUBJECT_BYTES] = {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0};
    start_text(test);
    put_text(seen.raised ? "`raise` kind " : "`over` kind ");
    core_buf_put_u64(&text_buf, seen.kind);
    CHECK(test, core_str_eq(cells[CELL_NOTICE], core_buf_str(&text_buf)));
    bool by_window = cell_is(cells[CELL_CAUSE], "`account`, `window`, `group`");
    CHECK(test, by_window || cell_is(cells[CELL_CAUSE], "`account`, `0`, `group`"));
    CHECK(test, memcmp(seen.subject, by_window ? window_cause : plain_cause, NOTICE_SUBJECT_BYTES) == 0);
}

static void put_choices(void) {
    if (seen.raise.choices == 0) put_text("-");
    for (uint8_t index = 0; index < seen.raise.choices; index++) {
        put_text(index > 0 ? "; `" : "`");
        core_buf_put(&text_buf, seen.texts.choices[index].bytes, seen.texts.choices[index].len);
        put_text(seen.raise.proposal == index + 1u ? "` (proposal when the end is known)" : "`");
    }
}

static void check_choices_and_end(ctest_t *test, const core_str_t *cells, const fact_row *row) {
    start_text(test);
    put_choices();
    CHECK(test, core_str_eq(cells[CELL_CHOICES], core_buf_str(&text_buf)));
    start_text(test);
    put_text(seen.raised ? fact_rows[row->end_row].label : "-");
    if (seen.raise.choices > 0) put_text("; an answer");
    if (seen.raise.proposal > 0) put_text("; the proposal at the end time");
    CHECK(test, core_str_eq(cells[CELL_ENDS], core_buf_str(&text_buf)));
    if (!seen.raised) return;
    set_sample(&fact_rows[row->end_row]);
    make_event(test, &ended);
    CHECK(test, !ended.raised);
    CHECK_EQ_U64(test, ended.kind, seen.kind);
    CHECK(test, memcmp(ended.subject, seen.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_readme_table_matches_all_facts(ctest_t *test) {
    read_tables(test);
    for (size_t index = 0; index < FACT_ROWS; index++) {
        const core_str_t *cells = fact_cells[index];
        CHECK(test, cell_is(cells[CELL_FACT], fact_rows[index].label));
        set_sample(&fact_rows[index]);
        make_event(test, &seen);
        check_notice_and_cause(test, cells);
        CHECK(test, seen.raised != cell_is(cells[CELL_TITLE], "-"));
        expand_cell(test, cells[CELL_TITLE], 0);
        check_part(test, seen.texts.title);
        CHECK(test, seen.raised != cell_is(cells[CELL_WORDS], "-"));
        expand_cell(test, cells[CELL_WORDS], 0);
        check_part(test, seen.texts.words);
        check_choices_and_end(test, cells, &fact_rows[index]);
    }
}

static size_t check_place_in_all_words(ctest_t *test, size_t place) {
    size_t used = 0;
    for (size_t index = 0; index < FACT_ROWS; index++) {
        core_str_t words = fact_cells[index][CELL_WORDS];
        if (core_str_find(words, inner_text(place_cells[place][CELL_PLACE])) == CORE_NPOS) continue;
        set_sample(&fact_rows[index]);
        change_number(&place_rows[place]);
        take_away(&place_rows[place]);
        make_event(test, &seen);
        expand_cell(test, words, place);
        check_part(test, seen.texts.words);
        used++;
    }
    return used;
}

static void t_readme_places_have_their_exact_words(ctest_t *test) {
    read_tables(test);
    for (size_t index = 0; index < PLACE_ROWS; index++) {
        CHECK(test, cell_is(place_cells[index][CELL_PLACE], place_rows[index].mark));
        CHECK(test, cell_is(place_cells[index][CELL_WHEN], place_rows[index].when));
        CHECK(test, check_place_in_all_words(test, index) > 0);
    }
}

CTEST_SUITE("from_accounts_readme",
            {"readme_table_matches_all_facts", t_readme_table_matches_all_facts},
            {"readme_places_have_their_exact_words", t_readme_places_have_their_exact_words})

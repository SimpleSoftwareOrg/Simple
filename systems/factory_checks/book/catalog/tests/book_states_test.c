#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/checks_book_readme.h"
#include "systems/factory_checks/book/catalog/checks_book_states.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

enum { TEXT_ROOM = 4096, STATES = 4, WHYS = 11, BYS = 3, COLUMNS = 4, LINE_ROOM = 80 };

enum { STATE_NUMBERS = STATES + 2, BY_NUMBERS = BYS + 2, CELLS = (WHYS + 2) * STATE_NUMBERS * STATE_NUMBERS * BY_NUMBERS };

typedef struct state_table {
    bool states[STATE_NUMBERS];
    bool moves[CELLS];
    uint32_t lines;
} state_table;

static state_table table;
static char made[TEXT_ROOM];

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t file_text(void) {
    return (core_str_t){(const char *)checks_book_states, checks_book_states_len};
}

static core_str_t next_part(core_str_t *rest, const char *mark) {
    core_str_t part;
    (void)core_str_split_once(*rest, word(mark), &part, rest);
    return part;
}

static core_str_t section(const char *title) {
    core_str_t rest = {(const char *)checks_book_readme, checks_book_readme_len};
    core_str_t table_text;
    (void)core_str_split_once(rest, word(title), NULL, &rest);
    (void)core_str_split_once(rest, word("|---"), NULL, &rest);
    (void)core_str_split_once(rest, word("\n"), NULL, &rest);
    (void)core_str_split_once(rest, word("\n\n"), &table_text, NULL);
    return table_text;
}

static core_str_t next_row(core_str_t *rows, core_str_t cells[COLUMNS]) {
    core_str_t line = next_part(rows, "\n");
    core_str_t rest = line;
    next_part(&rest, "| ");
    for (size_t column = 0; column < COLUMNS; column++) cells[column] = next_part(&rest, " | ");
    return line;
}

static void put_line(core_buf_t *into, const core_str_t *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (index != 0) core_buf_put_char(into, '\t');
        core_buf_put_str(into, words[index]);
    }
    core_buf_put_char(into, '\n');
}

static void put_states(core_buf_t *into) {
    core_str_t rows = section("### States");
    core_str_t cells[COLUMNS];
    while (next_row(&rows, cells).len > 0) {
        core_str_t words[] = {word("state"), cells[0], cells[1]};
        put_line(into, words, sizeof words / sizeof words[0]);
    }
}

static void put_moves(core_buf_t *into) {
    core_str_t rows = section("### Moves");
    core_str_t cells[COLUMNS];
    while (next_row(&rows, cells).len > 0) {
        core_str_t why = next_part(&cells[0], " ");
        while (cells[1].len > 0) {
            core_str_t words[] = {word("move"), why, next_part(&cells[1], ", "), cells[2], cells[3]};
            put_line(into, words, sizeof words / sizeof words[0]);
        }
    }
}

static void compare(ctest_t *test, core_str_t want, core_str_t line) {
    char lines[2][LINE_ROOM] = {{0}};
    bool fits = want.len < LINE_ROOM && line.len < LINE_ROOM;
    CHECK(test, fits);
    if (!fits) return;
    if (want.len > 0) memcpy(lines[0], want.ptr, want.len);
    if (line.len > 0) memcpy(lines[1], line.ptr, line.len);
    CHECK_EQ_STR(test, lines[1], lines[0]);
}

static void t_the_file_is_the_two_tables_of_the_readme(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, made, sizeof made));
    put_states(&into);
    put_moves(&into);
    CHECK(test, !core_buf_overflow(&into));
    core_str_t wanted = core_buf_str(&into);
    core_str_t have = file_text();
    while (wanted.len > 0 || have.len > 0) {
        core_str_t want = next_part(&wanted, "\n");
        compare(test, want, next_part(&have, "\n"));
    }
}

static uint32_t cell_of(const book_move *move) {
    uint32_t states = (uint32_t)move->why * STATE_NUMBERS + move->from;
    return (states * STATE_NUMBERS + move->to_state) * BY_NUMBERS + move->by_whom;
}

static book_move move_of(uint32_t cell) {
    uint32_t states = cell / BY_NUMBERS;
    return (book_move){.why = (uint8_t)(states / STATE_NUMBERS / STATE_NUMBERS),
                       .from = (uint8_t)(states / STATE_NUMBERS % STATE_NUMBERS),
                       .to_state = (uint8_t)(states % STATE_NUMBERS),
                       .by_whom = (uint8_t)(cell % BY_NUMBERS)};
}

static uint8_t next_number(ctest_t *test, core_str_t *line, uint8_t most) {
    uint64_t number = 0;
    bool good = core_parse_u64(next_part(line, "\t"), &number) && number > 0 && number <= most;
    CHECK(test, good);
    return good ? (uint8_t)number : 0;
}

static void read_file(ctest_t *test) {
    core_str_t rest = file_text();
    memset(&table, 0, sizeof table);
    while (rest.len > 0) {
        core_str_t line = next_part(&rest, "\n");
        book_move move;
        table.lines++;
        if (core_str_eq(next_part(&line, "\t"), word("state"))) {
            table.states[next_number(test, &line, STATES)] = true;
            continue;
        }
        move.why = next_number(test, &line, WHYS);
        move.from = next_number(test, &line, STATES);
        move.to_state = next_number(test, &line, STATES);
        move.by_whom = next_number(test, &line, BYS);
        table.moves[cell_of(&move)] = true;
    }
}

static const ev_field *field_of(const ev_entry *entry, const char *name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return &entry->fields[index];
    }
    return NULL;
}

static void expect_range(ctest_t *test, const ev_entry *entry, const char *name, const bool *used) {
    const ev_field *field = field_of(entry, name);
    CHECK(test, field != NULL);
    for (int64_t number = 0; field != NULL && number < STATE_NUMBERS; number++) {
        CHECK_EQ_I64(test, used[number], number >= field->low && number <= field->high);
    }
}

static void t_the_table_of_states_is_the_table_of_the_ranges(ctest_t *test) {
    bool from_used[STATE_NUMBERS] = {false};
    bool next_used[STATE_NUMBERS] = {false};
    uint32_t reasons = 0;
    read_file(test);
    for (uint32_t cell = 0; cell < CELLS; cell++) {
        if (!table.moves[cell]) continue;
        book_move move = move_of(cell);
        next_used[move.to_state] = true;
        from_used[move.from] = true;
        reasons |= 1u << move.why;
    }
    expect_range(test, &book_moved_entry, "from", from_used);
    expect_range(test, &book_moved_entry, "from", table.states);
    expect_range(test, &book_moved_entry, "to_state", next_used);
    table.states[BOOK_DRAWN] = false;
    expect_range(test, &book_known_entry, "state", table.states);
    CHECK_EQ_I64(test, field_of(&book_moved_entry, "why")->high, WHYS);
    CHECK_EQ_I64(test, field_of(&book_moved_entry, "by_whom")->high, BYS);
    CHECK_EQ_U64(test, reasons, ((1u << WHYS) - 1) << 1);
}

static book_moved record_of(const book_move *move) {
    bool by_list = move->why == BOOK_MOVED_LIST;
    bool has_runs = move->why != BOOK_MOVED_OTHER_VERSION;
    book_moved moved = {.check = 1, .project = 1, .from = move->from, .to_state = move->to_state, .why = move->why, .by_whom = move->by_whom};
    moved.yes = by_list ? 1 : 0;
    moved.yes_form = by_list ? BOOK_YES_COMMIT : BOOK_YES_NONE;
    moved.proof[0] = move->to_state == BOOK_REMOVED ? 1 : 0;
    moved.rule = move->by_whom == BOOK_BY_RULE ? 1 : 0;
    moved.corner = move->to_state == BOOK_DRAWN ? 2 : 0;
    moved.share = move->to_state == BOOK_DRAWN ? 100 : BOOK_EVERY_EDIT;
    if (move->to_state == BOOK_REMOVED) moved.share = 0;
    moved.runs = has_runs ? 1 : 0;
    moved.began = moved.runs;
    moved.most = moved.runs;
    moved.misses = 1;
    return moved;
}

static void t_every_pair_that_the_table_does_not_name_is_refused(ctest_t *test) {
    uint32_t taken = 0;
    read_file(test);
    for (uint32_t cell = 0; cell < CELLS; cell++) {
        book_move move = move_of(cell);
        bool want = table.moves[cell];
        book_moved moved = record_of(&move);
        CHECK_EQ_I64(test, book_move_allowed(&move), want);
        CHECK_EQ_I64(test, book_moved_sound(&moved), want);
        taken += want ? 1 : 0;
    }
    CHECK_EQ_U64(test, taken, table.lines - STATES);
    CHECK_EQ_U64(test, taken, 18);
}

CTEST_SUITE("book_states",
            {"the_file_is_the_two_tables_of_the_readme", t_the_file_is_the_two_tables_of_the_readme},
            {"the_table_of_states_is_the_table_of_the_ranges", t_the_table_of_states_is_the_table_of_the_ranges},
            {"every_pair_that_the_table_does_not_name_is_refused", t_every_pair_that_the_table_does_not_name_is_refused})

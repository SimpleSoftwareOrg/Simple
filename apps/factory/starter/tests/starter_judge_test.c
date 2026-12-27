#include <string.h>

#include "apps/factory/starter/starter_rules.h"
#include "ctest/ctest.h"

static char again[STARTER_NOTE_BYTES];
static char text[STARTER_NOTE_BYTES];
static starter_note note;
static starter_note found;

static void one_note(void) {
    memset(&note, 0, sizeof note);
    note.run = 7;
    note.process = 4321;
    note.begun_ms = 99;
    note.key = UINT64_MAX;
    note.stage = STARTER_READY;
    note.why = STARTER_WHY_LATE;
    note.ends_ms = 88;
    note.proven = true;
    memcpy(note.boot, "0a1b-2c", sizeof "0a1b-2c");
    note.backs = 1;
    note.cuts = 2;
    note.leaves = 3;
    note.digest.bytes[0] = 0xAB;
    (void)starter_part_put(&note.attached, core_str_from_cstr("money"), &note.digest);
    (void)starter_part_put(&note.left, core_str_from_cstr("front_2"), &note.digest);
}

static core_str_t write_down(void) {
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    (void)starter_note_write(&note, &into);
    return core_buf_str(&into);
}

static void t_a_note_is_read_as_it_was_written(ctest_t *test) {
    core_str_t written;
    one_note();
    written = write_down();
    CHECK(test, starter_note_read(written, &found, again));
    CHECK_EQ_U64(test, found.run * 10000 + found.process, 74321);
    CHECK_EQ_U64(test, found.key - found.begun_ms, UINT64_MAX - 99);
    CHECK_EQ_U64(test, found.backs * 100 + found.cuts * 10 + found.leaves, 123);
    CHECK(test, found.stage == STARTER_READY && found.proven);
    CHECK(test, found.why == STARTER_WHY_LATE && found.ends_ms == 88);
    CHECK_EQ_STR(test, found.boot, "0a1b-2c");
    CHECK(test, starter_same(&found.digest, &note.digest));
    CHECK_EQ_U64(test, found.attached.count * 10 + found.left.count, 11);
    CHECK_EQ_STR(test, found.left.rows[0].name, "front_2");
}

static void t_a_note_cut_at_any_byte_is_refused(ctest_t *test) {
    core_str_t written;
    one_note();
    written = write_down();
    for (size_t bytes = 0; bytes < written.len; bytes++) {
        CHECK(test, !starter_note_read((core_str_t){written.ptr, bytes}, &found, again) && found.run == 0);
    }
}

static void t_a_note_in_another_spelling_is_refused(ctest_t *test) {
    static char other[STARTER_NOTE_BYTES];
    core_buf_t into;
    core_str_t written;
    const size_t head = sizeof "starter 1\nrun " - 1u;
    one_note();
    written = write_down();
    (void)core_buf_init(&into, other, sizeof other);
    core_buf_put(&into, written.ptr, head);
    core_buf_put_char(&into, '0');
    core_buf_put(&into, written.ptr + head, written.len - head);
    CHECK(test, starter_note_read(written, &found, again));
    CHECK(test, !starter_note_read(core_buf_str(&into), &found, again));
    CHECK_EQ_U64(test, found.run, 0);
}

static void t_the_judge_knows_each_end(ctest_t *test) {
    static const starter_next fresh[] = {STARTER_FINISH, STARTER_GO_BACK, STARTER_GO_BACK, STARTER_AGAIN, STARTER_GO_BACK, STARTER_GO_BACK};
    static const starter_next proven[] = {STARTER_FINISH, STARTER_AGAIN, STARTER_AGAIN, STARTER_AGAIN, STARTER_AGAIN, STARTER_GO_BACK};
    for (uint32_t end = STARTER_CLEAN; end <= STARTER_NOT_WHOLE; end++) {
        memset(&note, 0, sizeof note);
        note.stage = STARTER_READY;
        note.process = 7;
        note.why = STARTER_WHY_LATE;
        note.ends_ms = 5;
        CHECK_EQ_I64(test, starter_judge(&note, (starter_end)end), fresh[end]);
        CHECK(test, note.stage == STARTER_IDLE && note.process == 0 && note.why == STARTER_WHY_NOT && note.ends_ms == 0);
        note.proven = true;
        CHECK_EQ_I64(test, starter_judge(&note, (starter_end)end), proven[end]);
        note.proven = false;
        note.backs = STARTER_BACKS_MOST;
        note.cuts = STARTER_CUTS_MOST - 1;
        CHECK_EQ_I64(test, starter_judge(&note, (starter_end)end), end == STARTER_CLEAN ? STARTER_FINISH : STARTER_STOP);
    }
}

static void t_a_program_that_did_not_run_blames_no_system(ctest_t *test) {
    one_note();
    note.leaves = 0;
    note.cuts = 0;
    note.proven = false;
    CHECK_EQ_I64(test, starter_judge(&note, STARTER_NOT_BEGUN), STARTER_GO_BACK);
    CHECK_EQ_I64(test, starter_judge(&note, STARTER_NOT_WHOLE), STARTER_GO_BACK);
    CHECK_EQ_I64(test, starter_judge(&note, STARTER_LATE), STARTER_LEAVE_SYSTEMS);
}

static starter_say says(const char *line) {
    return starter_word_read(core_str_from_cstr(line)).say;
}

static void t_the_words_of_the_pipe(ctest_t *test) {
    static const char *const nothing[] = {"", "ready ", "Ready", "detached mo ney", "detached ../money", "detached 012345678901234567890123"};
    char line[] = "attached money 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const starter_word word = starter_word_read(core_str_from_cstr(line));
    CHECK(test, word.say == STARTER_SAYS_ATTACHED && word.part.digest.bytes[1] == 0x23);
    CHECK_EQ_STR(test, word.part.name, "money");
    line[sizeof line - 2] = 'F';
    CHECK(test, says(line) == STARTER_NOTHING);
    CHECK_EQ_I64(test, says("ready"), STARTER_SAYS_READY);
    CHECK_EQ_I64(test, says("ending"), STARTER_SAYS_ENDING);
    CHECK_EQ_I64(test, says("detached money"), STARTER_SAYS_DETACHED);
    for (uint32_t index = 0; index < sizeof nothing / sizeof nothing[0]; index++) CHECK_EQ_I64(test, says(nothing[index]), STARTER_NOTHING);
}

CTEST_SUITE("starter_judge",
            {"a_note_is_read_as_it_was_written", t_a_note_is_read_as_it_was_written},
            {"a_note_cut_at_any_byte_is_refused", t_a_note_cut_at_any_byte_is_refused},
            {"a_note_in_another_spelling_is_refused", t_a_note_in_another_spelling_is_refused},
            {"the_judge_knows_each_end", t_the_judge_knows_each_end},
            {"a_program_that_did_not_run_blames_no_system", t_a_program_that_did_not_run_blames_no_system},
            {"the_words_of_the_pipe", t_the_words_of_the_pipe})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

enum { FOUND_TITLE_MOST = 200, LINE_MOST = 96, WHY_MOST = 240, QUESTION_PLAIN_MOST = 4096, QUESTION_SEALED_MOST = 4136 };

typedef struct fault_find {
    fault_key about;
    uint64_t cause;
    uint64_t words_bytes;
    uint64_t proof_bytes;
    uint64_t not_run;
    uint8_t words_hash[FAULT_DIGEST_BYTES];
    uint8_t proof_hash[FAULT_DIGEST_BYTES];
    uint32_t project;
    uint8_t source;
    uint8_t cause_kind;
    uint8_t origin;
    uint8_t public;
    core_str_t title;
} fault_find;

typedef struct fault_question {
    fault_key item;
    uint64_t about;
    uint64_t run;
    int64_t until_us;
    uint32_t project;
    uint32_t text_person;
    uint32_t own;
    uint8_t about_kind;
    uint8_t said_by;
    uint8_t origin;
    uint8_t question_seal;
    core_str_t line;
    core_str_t why;
    core_str_t question;
} fault_question;

static fault_kit_record record;
static char title_room[FOUND_TITLE_MOST + 1];
static char line_room[LINE_MOST + 1];
static char why_room[WHY_MOST + 1];

static bool read_line(const char *line) {
    return fault_kit_read(core_str_from_cstr(line), &record) && fault_kit_is_valid(&record) && fault_kit_is_sound(&record);
}

static core_str_t text_at(size_t place, size_t length) {
    return (core_str_t){(const char *)record.bytes + place, length};
}

static core_str_t text_with(char *room, size_t capacity, const char *start, core_str_t rest) {
    core_buf_t text;
    if (!core_buf_init(&text, room, capacity)) return (core_str_t){room, 0};
    core_buf_put_str(&text, core_str_from_cstr(start));
    core_buf_put_str(&text, rest);
    return core_buf_overflow(&text) ? (core_str_t){room, 0} : core_buf_str(&text);
}

static core_str_t line_of(uint32_t item_number, const char *rest) {
    core_buf_t text;
    if (!core_buf_init(&text, line_room, sizeof line_room)) return (core_str_t){line_room, 0};
    core_buf_put_str(&text, core_str_from_cstr("Item "));
    core_buf_put_u64(&text, item_number);
    core_buf_put_str(&text, core_str_from_cstr(rest));
    return core_buf_overflow(&text) ? (core_str_t){line_room, 0} : core_buf_str(&text);
}

static fault_find find_of_control(void) {
    fault_control_wanted wanted;
    memcpy(&wanted, record.bytes, sizeof wanted);
    bool named = wanted.what == FAULT_WANTS_KIND;
    fault_find find = {
        .about = wanted.item, .cause = wanted.fault, .words_bytes = wanted.words_bytes, .proof_bytes = wanted.words_bytes,
        .not_run = wanted.writer, .project = wanted.project, .source = named ? 21 : 9,
        .cause_kind = named ? FAULT_CAUSE_KIND : FAULT_CAUSE_GUARD, .origin = wanted.origin, .public = wanted.public,
        .title = text_with(title_room, sizeof title_room, named ? "Name the kind of the fault. " : "Make the guard for: ",
                           text_at(sizeof wanted, wanted.name_bytes))};
    memcpy(find.words_hash, wanted.words_hash, sizeof find.words_hash);
    memcpy(find.proof_hash, wanted.words_hash, sizeof find.proof_hash);
    return find;
}

static fault_find find_of_sweep(void) {
    fault_sweep_wanted wanted;
    memcpy(&wanted, record.bytes, sizeof wanted);
    fault_find find = {
        .about = wanted.item, .cause = wanted.kind, .words_bytes = wanted.words_bytes, .proof_bytes = wanted.words_bytes,
        .not_run = wanted.writer_second != 0 ? wanted.writer_second : wanted.writer_first, .project = wanted.project, .source = 10,
        .cause_kind = FAULT_CAUSE_SWEEP, .origin = wanted.origin, .public = wanted.public,
        .title = text_with(title_room, sizeof title_room, "Look for more of the kind: ", text_at(sizeof wanted, wanted.name_bytes))};
    memcpy(find.words_hash, wanted.words_hash, sizeof find.words_hash);
    memcpy(find.proof_hash, wanted.words_hash, sizeof find.proof_hash);
    return find;
}

static fault_question question_of_excuse(void) {
    fault_excuse_wanted wanted;
    memcpy(&wanted, record.bytes, sizeof wanted);
    bool named = wanted.name_bytes != 0;
    uint32_t own = (uint32_t)(record.number & UINT32_MAX);
    core_str_t name = named ? text_at(sizeof wanted, wanted.name_bytes) : core_str_from_cstr("none yet");
    const char *asked = wanted.asks == FAULT_ASKS_FOR_TIME ? ": may it stay without a guard?" : ": was it no fault?";
    return (fault_question){
        .item = wanted.item, .about = wanted.fault, .run = wanted.said_by == FAULT_BY_AGENT ? wanted.run : 0, .until_us = wanted.until_us,
        .project = wanted.project, .text_person = wanted.reason_seal != 0 ? wanted.person : 0, .own = own == 0 ? 1 : own,
        .about_kind = wanted.asks == FAULT_ASKS_FOR_TIME ? 5 : 8, .said_by = wanted.said_by, .origin = wanted.origin, .question_seal = wanted.reason_seal,
        .line = line_of(wanted.item_number, asked),
        .why = text_with(why_room, sizeof why_room, "Kind of fault: ", name),
        .question = text_at(sizeof wanted + wanted.name_bytes, wanted.reason_bytes)};
}

static void expect_filled(ctest_t *test, const uint64_t *numbers, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, numbers[index] != 0);
}

static void expect_text(ctest_t *test, core_str_t text, size_t most) {
    CHECK(test, text.len != 0);
    CHECK(test, text.len <= most);
}

static void check_find(ctest_t *test, const fault_find *find) {
    static const uint8_t empty[FAULT_DIGEST_BYTES];
    const uint64_t numbers[] = {find->about.seq, find->about.cluster, find->about.epoch, find->cause,      find->cause_kind,
                                find->project,   find->words_bytes,   find->proof_bytes, find->origin};
    expect_filled(test, numbers, sizeof numbers / sizeof numbers[0]);
    CHECK(test, memcmp(find->words_hash, empty, sizeof empty) != 0);
    CHECK_EQ_MEM(test, find->proof_hash, sizeof find->proof_hash, find->words_hash, sizeof find->words_hash);
    expect_text(test, find->title, FOUND_TITLE_MOST);
}

static void check_question(ctest_t *test, const fault_question *question) {
    const uint64_t numbers[] = {question->about, question->project, question->own, question->origin};
    expect_filled(test, numbers, sizeof numbers / sizeof numbers[0]);
    CHECK_EQ_I64(test, question->run != 0, question->said_by == FAULT_BY_AGENT);
    CHECK_EQ_I64(test, question->until_us != 0, question->about_kind == 5);
    CHECK_EQ_I64(test, question->text_person != 0, question->question_seal != 0);
    expect_text(test, question->line, LINE_MOST);
    expect_text(test, question->why, WHY_MOST);
    expect_text(test, question->question, question->question_seal == 0 ? QUESTION_PLAIN_MOST : QUESTION_SEALED_MOST);
}

static void put_longest_excuse(void) {
    fault_excuse_wanted wanted;
    memcpy(&wanted, record.bytes, sizeof wanted);
    wanted.name_bytes = FAULT_NAME_MOST;
    wanted.reason_bytes = FAULT_REASON_HELD_MOST;
    wanted.reason_seal = 1;
    wanted.item_number = UINT32_MAX;
    wanted.said_by = FAULT_BY_PERSON;
    wanted.run = 0;
    memcpy(record.bytes, &wanted, sizeof wanted);
    memset(record.bytes + sizeof wanted, 'n', FAULT_NAME_MOST);
    memset(record.bytes + sizeof wanted + FAULT_NAME_MOST, 's', FAULT_REASON_HELD_MOST);
    record.length = (uint32_t)sizeof wanted + FAULT_NAME_MOST + FAULT_REASON_HELD_MOST;
}

static void t_a_wish_alone_makes_a_piece_of_work(ctest_t *test) {
    CHECK(test, read_line(fault_kit_good[FAULT_KIT_CONTROL_WANTED]));
    fault_find find = find_of_control();
    check_find(test, &find);
    CHECK_EQ_U64(test, find.source, 9);
    CHECK_EQ_U64(test, find.cause, 1100);
    CHECK_EQ_U64(test, find.not_run, 411);
    CHECK(test, core_str_eq(find.title, core_str_from_cstr("Make the guard for: a list is full")));
    CHECK(test, read_line(fault_kit_good[FAULT_KIT_SWEEP_WANTED]));
    find = find_of_sweep();
    check_find(test, &find);
    CHECK_EQ_U64(test, find.project, 3);
    CHECK_EQ_U64(test, find.not_run, 413);
    CHECK(test, core_str_eq(find.title, core_str_from_cstr("Look for more of the kind: a list is full")));
}

static void t_a_wish_for_a_name_needs_no_kind(ctest_t *test) {
    CHECK(test, read_line("1 control_wanted fault=1100 item=910 words_bytes=9 words_hash=d:w project=2 item_number=16 round=1 what=1 why=2 origin=4"));
    fault_find find = find_of_control();
    check_find(test, &find);
    CHECK_EQ_U64(test, find.source, 21);
    CHECK_EQ_U64(test, find.cause_kind, FAULT_CAUSE_KIND);
    CHECK_EQ_U64(test, find.not_run, 0);
}

static void t_an_excuse_alone_makes_a_question(ctest_t *test) {
    CHECK(test, read_line(fault_kit_good[FAULT_KIT_EXCUSE_WANTED]));
    fault_question question = question_of_excuse();
    check_question(test, &question);
    CHECK(test, core_str_eq(question.line, core_str_from_cstr("Item 19: may it stay without a guard?")));
    CHECK(test, core_str_eq(question.why, core_str_from_cstr("Kind of fault: a list is full")));
    put_longest_excuse();
    CHECK(test, fault_kit_is_valid(&record) && fault_kit_is_sound(&record));
    question = question_of_excuse();
    check_question(test, &question);
    CHECK_EQ_U64(test, question.question.len, FAULT_REASON_HELD_MOST);
    CHECK_EQ_U64(test, question.text_person, 4);
}

static void t_a_question_needs_no_name_and_no_item(ctest_t *test) {
    CHECK(test, read_line("7 excuse_wanted fault=1300 run=6 project=2 item_number=19 reason_bytes=5 said_by=2 origin=3 asks=2 | none."));
    fault_question question = question_of_excuse();
    check_question(test, &question);
    CHECK_EQ_U64(test, question.item.seq, 0);
    CHECK_EQ_U64(test, question.about_kind, 8);
    CHECK(test, core_str_eq(question.line, core_str_from_cstr("Item 19: was it no fault?")));
    CHECK(test, core_str_eq(question.why, core_str_from_cstr("Kind of fault: none yet")));
}

static void t_two_wishes_are_two_questions(ctest_t *test) {
    CHECK(test, read_line(fault_kit_good[FAULT_KIT_EXCUSE_WANTED]));
    fault_question first = question_of_excuse();
    CHECK(test, fault_kit_change_to(&record, "until_us=h900"));
    record.number = 1340;
    fault_question second = question_of_excuse();
    CHECK_EQ_U64(test, first.about, second.about);
    CHECK(test, first.until_us != second.until_us);
    CHECK_EQ_U64(test, first.own, 1320);
    CHECK_EQ_U64(test, second.own, 1340);
    record.number = 1ULL << 32;
    CHECK_EQ_U64(test, question_of_excuse().own, 1);
}

CTEST_SUITE("fault_wish",
            {"a_wish_alone_makes_a_piece_of_work", t_a_wish_alone_makes_a_piece_of_work},
            {"a_wish_for_a_name_needs_no_kind", t_a_wish_for_a_name_needs_no_kind},
            {"an_excuse_alone_makes_a_question", t_an_excuse_alone_makes_a_question},
            {"a_question_needs_no_name_and_no_item", t_a_question_needs_no_name_and_no_item},
            {"two_wishes_are_two_questions", t_two_wishes_are_two_questions})

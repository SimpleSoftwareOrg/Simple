#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

typedef struct exam_bad_case {
    const char *row;
    uint32_t offset;
    uint8_t field;
    uint8_t code;
} exam_bad_case;

static const char *const valid_row =
    "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=coder vendor=anthropic program=claude model=invented/coder-1 effort=high arm=none right=21 asked=30"
    " seconds=412 tokens=81000 price=350000\n";

static const char *const unknown_cost_row =
    "exam 1 digest=fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"
    " job=reader vendor=google program=agy model=invented/reader-1 effort=medium arm=map right=10 asked=20"
    " seconds=120 tokens=- price=-";

static const char *const dup_row_changed_stats =
    "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=coder vendor=google program=claude model=invented/coder-1 effort=low arm=other right=29 asked=30"
    " seconds=999 tokens=5 price=1";

static const char *const single_key_rows[] = {
    "exam 1 digest=1123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=coder vendor=anthropic program=claude model=invented/coder-1 effort=high arm=none right=21 asked=30"
    " seconds=412 tokens=81000 price=350000",
    "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=reader vendor=anthropic program=claude model=invented/coder-1 effort=high arm=none right=21 asked=30"
    " seconds=412 tokens=81000 price=350000",
    "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=coder vendor=anthropic program=agy model=invented/coder-1 effort=high arm=none right=21 asked=30"
    " seconds=412 tokens=81000 price=350000",
    "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    " job=coder vendor=anthropic program=claude model=invented/coder-2 effort=high arm=none right=21 asked=30"
    " seconds=412 tokens=81000 price=350000",
};

static const exam_bad_case bad_cases[] = {
    {"", 0, MARKS_FIELD_HEAD, MARKS_EXAM_EMPTY},
    {"\n", 0, MARKS_FIELD_HEAD, MARKS_EXAM_EMPTY},
    {"run 1", 0, MARKS_FIELD_HEAD, MARKS_EXAM_BAD_HEAD},
    {"exam 2", 5, MARKS_FIELD_VERSION, MARKS_EXAM_BAD_VERSION},
    {"exam 1 sum=abc", 7, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_KEY},
    {"exam 1 digest=0123", 14, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=A123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
     14, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=wizard",
     83, MARKS_FIELD_JOB, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=other",
     96, MARKS_FIELD_VENDOR, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=vim", 114, MARKS_FIELD_PROGRAM, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=-bad", 127, MARKS_FIELD_MODEL, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=huge", 137, MARKS_FIELD_EFFORT, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=Bad", 145, MARKS_FIELD_ARM, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=01 asked=1 seconds=0 tokens=0 price=0",
     156, MARKS_FIELD_RIGHT, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=0 asked=0 seconds=0 tokens=0 price=0",
     164, MARKS_FIELD_ASKED, MARKS_EXAM_ASKED_ZERO},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=5 asked=4 seconds=0 tokens=0 price=0",
     156, MARKS_FIELD_RIGHT, MARKS_EXAM_RIGHT_OVER_ASKED},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=4294967296 tokens=0 price=0",
     183, MARKS_FIELD_SECONDS, MARKS_EXAM_OVERFLOW},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=1000000000000000 price=0",
     198, MARKS_FIELD_TOKENS, MARKS_EXAM_OVERFLOW},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=0 price=0 extra",
     192, MARKS_FIELD_END, MARKS_EXAM_EXTRA},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=0",
     184, MARKS_FIELD_PRICE, MARKS_EXAM_MISSING},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=0 price=0\r\n",
     192, MARKS_FIELD_PRICE, MARKS_EXAM_BAD_VALUE},
    {"exam 1  digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
     7, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=0 price=1000000000000000",
     206, MARKS_FIELD_PRICE, MARKS_EXAM_OVERFLOW},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=123456789012345a price=0",
     198, MARKS_FIELD_TOKENS, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=-1 price=0",
     183, MARKS_FIELD_TOKENS, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=1 seconds=1 tokens=0 price=0 ",
     192, MARKS_FIELD_END, MARKS_EXAM_EXTRA},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=65536",
     160, MARKS_FIELD_RIGHT, MARKS_EXAM_OVERFLOW},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=none right=1 asked=65536",
     168, MARKS_FIELD_ASKED, MARKS_EXAM_OVERFLOW},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model= effort=low",
     127, MARKS_FIELD_MODEL, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm",
     127, MARKS_FIELD_MODEL, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder vendor=anthropic"
     " program=claude model=m1 effort=low arm=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     145, MARKS_FIELD_ARM, MARKS_EXAM_BAD_VALUE},
    {"exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0",
     14, MARKS_FIELD_DIGEST, MARKS_EXAM_BAD_VALUE},
    {"exam\t1", 4, MARKS_FIELD_HEAD, MARKS_EXAM_BAD_VALUE},
};

static void check_first_exam_payload(ctest_t *test, const crew_exam_done *done) {
    CHECK_EQ_U64(test, done->job, CREW_JOB_CODER);
    CHECK_EQ_U64(test, done->vendor, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, done->program, CREW_CLAUDE_CODE);
    CHECK_EQ_U64(test, done->effort, CREW_EFFORT_HIGH);
    CHECK_EQ_U64(test, done->right, 21);
    CHECK_EQ_U64(test, done->asked, 30);
    CHECK_EQ_U64(test, done->seconds, 412);
    CHECK_EQ_U64(test, done->tokens, 81000);
    CHECK_EQ_U64(test, done->list_price, 350000);
    CHECK_EQ_U64(test, done->model_bytes, 16);
}

static void check_single_key_changes(ctest_t *test, uint64_t first) {
    uint64_t made = 0;
    for (uint32_t idx = 0; idx < sizeof single_key_rows / sizeof single_key_rows[0]; idx++) {
        CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, single_key_rows[idx], &made),
                     CREW_DONE);
        CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 1);
        CHECK(test, made != first);
    }
}

static void t_an_exam_row_becomes_one_event(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    uint64_t third = 0;
    crew_exam_done done = {0};
    const marks_exam *exam;
    CHECK(test, marks_bench_open());
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, valid_row, &first), CREW_DONE);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 1);
    CHECK(test, marks_bench_output(CREW_KIND_EXAM_DONE, 0, &done, sizeof done));
    check_first_exam_payload(test, &done);
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, dup_row_changed_stats, &second),
                 CREW_DONE);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 0);
    CHECK_EQ_U64(test, second, first);
    check_single_key_changes(test, first);
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, unknown_cost_row, &third),
                 CREW_DONE);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 1);
    CHECK(test, third != first);
    exam = marks_find_exam(marks_bench_book(), third);
    CHECK(test, exam != NULL && exam->tokens == 0 && exam->list_price == 0);
    CHECK(test, marks_bench_folds_again());
}

static void t_broken_rows_refused_with_place(ctest_t *test) {
    marks_exam_parsed parsed;
    marks_exam_err err;
    uint64_t made = 99;
    uint64_t asked;
    CHECK(test, marks_bench_open());
    for (uint32_t idx = 0; idx < sizeof bad_cases / sizeof bad_cases[0]; idx++) {
        uint32_t len = strlen(bad_cases[idx].row) & UINT32_MAX;
        CHECK(test, !marks_parse_exam((const unsigned char *)bad_cases[idx].row, len, &parsed, &err));
        CHECK_EQ_U64(test, err.offset, bad_cases[idx].offset);
        CHECK_EQ_U64(test, err.field, bad_cases[idx].field);
        CHECK_EQ_U64(test, err.code, bad_cases[idx].code);
    }
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, valid_row, &made), CREW_DONE);
    asked = marks_bench_next_seq();
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, bad_cases[15].row, &made),
                 CREW_BAD_VALUE);
    CHECK_EQ_U64(test, made, 0);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 0);
    CHECK_EQ_U64(test, marks_bench_book()->last_exam_err.field, MARKS_FIELD_RIGHT);
    CHECK_EQ_U64(test, marks_bench_book()->last_exam_err.code, MARKS_EXAM_RIGHT_OVER_ASKED);
    CHECK_EQ_U64(test, marks_bench_book()->last_exam_err.offset, 156);
    CHECK_EQ_U64(test, marks_bench_book()->last_exam_err.asked, asked);
    CHECK_EQ_U64(test, marks_bench_book()->bad_exams, 1);
    CHECK(test, marks_bench_folds_again());
}

static const crew_asked bad_envelopes[] = {
    {.about = 1}, {.second = 1}, {.value = 1}, {.until_us = 1}, {.text_seal = 1},
};

static void check_exam_envelope(ctest_t *test, crew_asked bad) {
    uint64_t made = 99;
    bad.person = MARKS_BENCH_OWNER;
    bad.what = CREW_ASK_EXAM;
    bad.caller = CREW_CALLER_PERSON;
    bad.text_bytes = strlen(valid_row) & UINT16_MAX;
    CHECK_EQ_U64(test, marks_bench_ask_raw(&bad, (const unsigned char *)valid_row, bad.text_bytes, &made),
                 CREW_BAD_VALUE);
    CHECK_EQ_U64(test, made, 0);
}

static void t_exam_authority_and_envelope(ctest_t *test) {
    static unsigned char huge[CREW_TEXT_MOST + 1];
    marks_exam_parsed parsed;
    marks_exam_err err;
    uint64_t made = 99;
    memset(huge, 'a', sizeof huge);
    CHECK(test, !marks_parse_exam(huge, sizeof huge, &parsed, &err));
    CHECK_EQ_U64(test, err.code, MARKS_EXAM_TOO_LONG);
    CHECK(test, !marks_parse_exam(huge, CREW_TEXT_MOST, &parsed, &err));
    CHECK_EQ_U64(test, err.code, MARKS_EXAM_BAD_HEAD);
    CHECK(test, marks_bench_open());
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_STRANGER, CREW_CALLER_PERSON, valid_row, &made),
                 CREW_NOT_YOURS);
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PROGRAM, valid_row, &made),
                 CREW_NOT_AGREED);
    for (uint32_t idx = 0; idx < sizeof bad_envelopes / sizeof bad_envelopes[0]; idx++) {
        check_exam_envelope(test, bad_envelopes[idx]);
    }
    CHECK_EQ_U64(test, marks_bench_book()->exams[0].number, 0);
    CHECK_EQ_U64(test, marks_bench_book()->bad_exams, 0);
}

CTEST_SUITE("marks_exam",
            {"an_exam_row_becomes_one_event", t_an_exam_row_becomes_one_event},
            {"broken_rows_refused_with_place", t_broken_rows_refused_with_place},
            {"exam_authority_and_envelope", t_exam_authority_and_envelope})

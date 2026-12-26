#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landquestion/tests/landquestionkit.h"

enum { FIELDS = 12, CHANGES = FIELDS + 1, FRESH = 0xc1 };

#define TARGETS_AHEAD "//lib/a:a_test //lib/b:b_test //lib/c:c_test"
#define TARGETS_LEFT "//lib/a:a_test //lib/b:b_test"
#define TARGET_REMOVED "//lib/c:c_test"

static const landquestion_digest fixed_digest = {{
    0xe2, 0xed, 0x24, 0x07, 0x78, 0xaa, 0x03, 0x0f, 0xd0, 0x9f, 0xee, 0xcd, 0x04, 0xbf, 0xbc, 0x05,
    0x17, 0xbf, 0x6e, 0x2e, 0xe7, 0x4d, 0xad, 0xea, 0xc7, 0x20, 0xeb, 0x4d, 0x44, 0x56, 0xca, 0x3b,
}};

static landquestionkit_text text;
static landquestionkit_text again;
static landquestion question;
static landquestion seen;
static landquestion_digest digests[CHANGES + 1];

static void t_the_same_question_has_the_same_digest(ctest_t *test) {
    core_str_t written;
    landquestion_digest sum;
    landquestionkit_question(&question);
    written = landquestionkit_write(&text, &question);
    CHECK_EQ_MEM(test, question.digest.bytes, sizeof question.digest.bytes, fixed_digest.bytes, sizeof fixed_digest.bytes);
    sum = landquestionkit_sum(written);
    CHECK(test, landquestionkit_same(&sum, &question.digest));
    CHECK_EQ_U64(test, landquestion_read(written, &seen), LANDQUESTION_FINE);
    CHECK(test, landquestionkit_same(&seen.digest, &question.digest));
    CHECK(test, core_buf_init(&again.into, again.bytes, sizeof again.bytes));
    core_buf_put_str(&again.into, core_str_from_cstr("a line before\n"));
    CHECK_EQ_U64(test, landquestion_write(&again.into, &seen), LANDQUESTION_FINE);
    CHECK(test, landquestionkit_same(&seen.digest, &question.digest));
}

static void change_figures(uint32_t field) {
    switch (field) {
        case 0: question.use = LANDQUESTION_GOOD; break;
        case 1: question.tree = core_str_from_cstr("git:0123456789abcdef0123456789abcdef01234568"); break;
        case 2: question.tree_ahead = core_str_from_cstr("git:09abcdef0123456789abcdef0123456789abcdef"); break;
        case 3: question.target_count++; break;
        case 4: question.required_checks_ahead--; break;
        default: question.gone_count++; break;
    }
}

static void change_digests(uint32_t field) {
    switch (field) {
        case 6: question.targets = landquestionkit_digest(FRESH); break;
        case 7: question.gone = landquestionkit_digest(FRESH); break;
        case 8: question.rules_ahead = landquestionkit_digest(FRESH); break;
        case 9: question.image_ahead = landquestionkit_digest(FRESH); break;
        case 10: question.program_ahead = landquestionkit_digest(FRESH); break;
        case 11: question.judge = landquestionkit_digest(FRESH); break;
        default: question.use = LANDQUESTION_ONE; break;
    }
}

static void t_every_single_changed_field_gives_another_digest(ctest_t *test) {
    for (uint32_t field = 0; field <= CHANGES; field++) {
        landquestionkit_question(&question);
        if (field < 6u) {
            change_figures(field);
        } else if (field < CHANGES) {
            change_digests(field);
        }
        CHECK(test, landquestionkit_write(&text, &question).len > 0u);
        digests[field] = question.digest;
        for (uint32_t before = 0; before < field; before++) {
            CHECK(test, !landquestionkit_same(&digests[field], &digests[before]));
        }
    }
}

static void t_a_removed_target_is_in_the_question(ctest_t *test) {
    landquestion_digest nothing_removed;
    core_str_t written;
    landquestionkit_question(&question);
    question.target_count = 3;
    question.targets = landquestionkit_sum(core_str_from_cstr(TARGETS_AHEAD));
    question.gone_count = 0;
    question.gone = (landquestion_digest){{0}};
    CHECK(test, landquestionkit_write(&text, &question).len > 0u);
    nothing_removed = question.digest;
    question.target_count = 2;
    question.targets = landquestionkit_sum(core_str_from_cstr(TARGETS_LEFT));
    question.gone_count = 1;
    question.gone = landquestionkit_sum(core_str_from_cstr(TARGET_REMOVED));
    written = landquestionkit_write(&text, &question);
    CHECK(test, !landquestionkit_same(&question.digest, &nothing_removed));
    CHECK(test, core_str_starts_with(landquestionkit_line(written, 6), core_str_from_cstr("gone 1 ")));
    CHECK_EQ_U64(test, landquestion_read(written, &seen), LANDQUESTION_FINE);
    CHECK_EQ_U64(test, seen.gone_count, 1);
    CHECK(test, landquestionkit_same(&seen.gone, &question.gone));
}

CTEST_SUITE("landquestion_digest", {"the_same_question_has_the_same_digest", t_the_same_question_has_the_same_digest},
            {"every_single_changed_field_gives_another_digest", t_every_single_changed_field_gives_another_digest},
            {"a_removed_target_is_in_the_question", t_a_removed_target_is_in_the_question})

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct swap {
    const char *old;
    const char *fresh;
    uint32_t line;
} swap;

static findingformkit_text sample;
static findingformkit_text changed;
static findingform form;
static findingform seen;
static findingform_refusal refusal;
static char long_why[FINDINGFORM_WHY_MAX + 2];
static char long_path[FINDINGFORM_PATH_MAX + 2];

static core_str_t whole(void) {
    findingformkit_sample(&form);
    return findingformkit_write(&sample, &form);
}

static void refuse_all(ctest_t *test, const swap *swaps, size_t count, findingform_reason wanted) {
    for (size_t place = 0u; place < count; place++) {
        core_str_t written = findingformkit_with(&changed, whole(), swaps[place].old, swaps[place].fresh);
        CHECK(test, written.len > 0u);
        CHECK(test, findingformkit_refused(written, wanted, swaps[place].line));
    }
}

static void t_version_and_unknown_word(ctest_t *test) {
    static const swap versions[] = {
        {"reading 1\n", "reading 2\n", 1u},
        {"reading 1\n", "reading 1 \n", 1u},
        {"reading 1\n", "reading 1\r\n", 1u},
        {"reading 1\n", "\nreading 1\n", 1u},
        {"reading 1\n", "", 1u},
    };
    static const swap unknown[] = {
        {"base ", "bases ", 2u},
        {"verdict ", "Verdict ", 4u},
        {"must ", " must ", 5u},
        {"note ", "\nnote ", 6u},
        {"note ", "warn ", 6u},
    };
    refuse_all(test, versions, COUNT(versions), FINDINGFORM_BAD_VERSION);
    refuse_all(test, unknown, COUNT(unknown), FINDINGFORM_UNKNOWN_WORD);
}

static void t_model_slips_are_refused(ctest_t *test) {
    static const swap bad[] = {
        {"base " FINDINGFORMKIT_BASE_HEX "\n", "base " FINDINGFORMKIT_BASE_HEX "\r\n", 2u},
        {"patch " FINDINGFORMKIT_PATCH_HEX "\n", "patch " FINDINGFORMKIT_PATCH_HEX " \n", 3u},
        {"verdict repair\n", "verdict approved\n", 4u},
        {"verdict repair\n", "verdict repair \n", 4u},
        {"restart.\n", "restart. \n", 5u},
        {"restart.\n", "restart.\r\n", 5u},
        {"end 2\n", "end 2 \n", 7u},
    };
    static const swap wrong_word[] = {
        {"verdict repair\n", "Verdict repair\n", 4u},
    };
    refuse_all(test, bad, COUNT(bad), FINDINGFORM_BAD_LINE);
    refuse_all(test, wrong_word, COUNT(wrong_word), FINDINGFORM_UNKNOWN_WORD);
}

static void t_bad_base_patch_and_verdict(ctest_t *test) {
    static const swap bad[] = {
        {"base " FINDINGFORMKIT_BASE_HEX, "base", 2u},
        {"base " FINDINGFORMKIT_BASE_HEX, "base 4b1d", 2u},
        {"base " FINDINGFORMKIT_BASE_HEX, "base " FINDINGFORMKIT_BASE_HEX "00", 2u},
        {"4b1d4b1d", "4B1d4b1d", 2u},
        {"4b1d4b1d", "4g1d4b1d", 2u},
        {"base " FINDINGFORMKIT_BASE_HEX, "base 0000000000000000000000000000000000000000", 2u},
        {"patch " FINDINGFORMKIT_PATCH_HEX, "patch 3f1c", 3u},
        {"patch " FINDINGFORMKIT_PATCH_HEX, "patch " FINDINGFORMKIT_PATCH_HEX "00", 3u},
        {"3f1c3f1c", "3F1c3f1c", 3u},
        {"3f1c3f1c", "3z1c3f1c", 3u},
        {"patch " FINDINGFORMKIT_PATCH_HEX, "patch 0000000000000000000000000000000000000000000000000000000000000000", 3u},
        {"verdict repair", "verdict", 4u},
        {"verdict repair", "verdict maybe", 4u},
    };
    refuse_all(test, bad, COUNT(bad), FINDINGFORM_BAD_LINE);
}

static void t_bad_paths_and_lines(ctest_t *test) {
    static const swap bad[] = {
        {"lib/door/entry.c 12", "/lib/door/entry.c 12", 5u},
        {"lib/door/entry.c 12", "lib/door/ 12", 5u},
        {"lib/door/entry.c 12", "lib//entry.c 12", 5u},
        {"lib/door/entry.c 12", ". 12", 5u},
        {"lib/door/entry.c 12", "./entry.c 12", 5u},
        {"lib/door/entry.c 12", "lib/./entry.c 12", 5u},
        {"lib/door/entry.c 12", "lib/. 12", 5u},
        {"lib/door/entry.c 12", ".. 12", 5u},
        {"lib/door/entry.c 12", "../entry.c 12", 5u},
        {"lib/door/entry.c 12", "lib/../entry.c 12", 5u},
        {"lib/door/entry.c 12", "lib/.. 12", 5u},
        {"lib/door/entry.c 12", "- 12", 5u},
        {"lib/door/entry.c 12", "lib/door/entry.c 012", 5u},
        {"lib/door/entry.c 12", "lib/door/entry.c +12", 5u},
        {"lib/door/entry.c 12", "lib/door/entry.c -12", 5u},
        {"lib/door/entry.c 12", "lib/door/entry.c 4294967296", 5u},
        {"lib/door/entry.c 12", "lib/door/entry.c  12", 5u},
        {"lib/door/entry.c 12 A", "lib/door/entry.c 12  A", 5u},
    };
    refuse_all(test, bad, COUNT(bad), FINDINGFORM_BAD_LINE);
    memset(long_path, 'p', FINDINGFORM_PATH_MAX + 1u);
    long_path[FINDINGFORM_PATH_MAX + 1u] = '\0';
    CHECK(test, findingformkit_refused(findingformkit_with(&changed, whole(), "lib/door/entry.c", long_path), FINDINGFORM_BAD_LINE, 5u));
}

static void t_hidden_signs_and_bad_why(ctest_t *test) {
    static const swap bad[] = {
        {"A ticket", "\x01ticket", 5u},
        {"A ticket", "A\tticket", 5u},
        {"A ticket", "A\x7fticket", 5u},
        {"A ticket", "A \xe2\x80\xae ticket", 5u},
        {"A ticket", "A\xe2\x80\x8bticket", 5u},
        {"A ticket", "A\xc2\x85ticket", 5u},
        {"A ticket", "A\xef\xb8\x8fticket", 5u},
        {"A ticket", "A\xe2\x80\x8dticket", 5u},
        {"A ticket", "A\xc3ticket", 5u},
        {"entry.c", "entry\xe2\x80\xae.c", 5u},
        {"entry.c", "entry\x01.c", 5u},
        {"A ticket that was used gets in a second time after a restart.", "   ", 5u},
        {"A ticket that was used gets in a second time after a restart.", "", 5u},
        {"must lib/door/entry.c 12 A ticket that was used gets in a second time after a restart.", "must lib/door/entry.c 12", 5u},
    };
    refuse_all(test, bad, COUNT(bad), FINDINGFORM_BAD_LINE);
    memset(long_why, 'w', FINDINGFORM_WHY_MAX + 1u);
    long_why[FINDINGFORM_WHY_MAX + 1u] = '\0';
    CHECK(test, findingformkit_refused(
                    findingformkit_with(&changed, whole(), "A ticket that was used gets in a second time after a restart.", long_why),
                    FINDINGFORM_BAD_LINE, 5u));
}

static void t_twice_missing_and_count(ctest_t *test) {
    static const swap twice[] = {
        {"patch ", "base bad\npatch ", 3u},
        {"verdict ", "patch bad\nverdict ", 4u},
        {"must ", "verdict bad\nmust ", 5u},
    };
    static const swap missing[] = {
        {"base " FINDINGFORMKIT_BASE_HEX "\n", "", 6u},
        {"patch " FINDINGFORMKIT_PATCH_HEX "\n", "", 6u},
        {"verdict repair\n", "", 6u},
    };
    static const swap counts[] = {
        {"end 2\n", "end 1\n", 7u},
        {"end 2\n", "end 3\n", 7u},
    };
    refuse_all(test, twice, COUNT(twice), FINDINGFORM_TWICE);
    refuse_all(test, missing, COUNT(missing), FINDINGFORM_MISSING);
    refuse_all(test, counts, COUNT(counts), FINDINGFORM_BAD_COUNT);
    CHECK(test, findingformkit_refused(findingformkit_with(&changed, whole(), "end 2\n", "end 02\n"), FINDINGFORM_BAD_LINE, 7u));
    CHECK(test, findingformkit_refused(findingformkit_with(&changed, whole(), "end 2\n", "end\n"), FINDINGFORM_BAD_LINE, 7u));
}

static void t_contradiction_and_after_end(ctest_t *test) {
    static const swap contradictions[] = {
        {"verdict repair\n", "verdict approve\n", 4u},
        {"must lib/door/entry.c 12 A ticket that was used gets in a second time after a restart.\n"
         "note lib/door/README.md 0 The limit of 64 tickets is not named.\nend 2\n",
         "note lib/door/README.md 0 The limit of 64 tickets is not named.\nend 1\n", 4u},
    };
    static const swap after_end[] = {
        {"end 2\n", "end 2\n\n", 8u},
        {"end 2\n", "end 2\nnote a.c 0 extra\n", 8u},
    };
    refuse_all(test, contradictions, COUNT(contradictions), FINDINGFORM_CONTRADICTION);
    refuse_all(test, after_end, COUNT(after_end), FINDINGFORM_AFTER_END);
}

static void t_sixty_five_findings_are_refused(ctest_t *test) {
    findingformkit_sample(&form);
    (void)core_buf_init(&sample.into, sample.bytes, sizeof sample.bytes);
    core_buf_put_str(&sample.into, core_str_from_cstr("reading 1\nbase " FINDINGFORMKIT_BASE_HEX "\npatch " FINDINGFORMKIT_PATCH_HEX
                                                      "\nverdict repair\n"));
    for (uint32_t place = 0u; place < FINDINGFORM_MAX; place++) {
        core_buf_put_str(&sample.into, core_str_from_cstr("must lib/a.c 1 bad\n"));
    }
    core_buf_put_str(&sample.into, core_str_from_cstr("note garbage\nend 65\n"));
    CHECK(test, findingformkit_refused(core_buf_str(&sample.into), FINDINGFORM_TOO_MANY, FINDINGFORM_MAX + 5u));
}

static void t_exact_size_limit(ctest_t *test) {
    size_t line_len;
    (void)core_buf_init(&sample.into, sample.bytes, sizeof sample.bytes);
    core_buf_put_str(&sample.into, core_str_from_cstr("reading 1\nbase " FINDINGFORMKIT_BASE_HEX "\npatch " FINDINGFORMKIT_PATCH_HEX
                                                      "\nverdict repair\n"));
    memset(long_why, 'x', FINDINGFORM_WHY_MAX);
    for (uint32_t place = 0u; place < FINDINGFORM_MAX - 1u; place++) {
        core_buf_put_str(&sample.into, core_str_from_cstr("must lib/entry00.c 1 "));
        core_buf_put(&sample.into, long_why, FINDINGFORM_WHY_MAX);
        core_buf_put_char(&sample.into, '\n');
    }
    line_len = FINDINGFORM_BYTES - core_buf_len(&sample.into) - (sizeof "must lib/a.c 1 \nend 64\n" - 1u);
    CHECK(test, line_len > 0u && line_len <= FINDINGFORM_WHY_MAX);
    core_buf_put_str(&sample.into, core_str_from_cstr("must lib/a.c 1 "));
    core_buf_put(&sample.into, long_why, line_len);
    core_buf_put_str(&sample.into, core_str_from_cstr("\nend 64\n"));
    CHECK_EQ_U64(test, core_buf_len(&sample.into), FINDINGFORM_BYTES);
    CHECK(test, findingform_read(core_buf_str(&sample.into), &seen, &refusal));
    core_buf_put_char(&sample.into, '\n');
    CHECK(test, findingformkit_refused(core_buf_str(&sample.into), FINDINGFORM_TOO_LONG, 0u));
}

CTEST_SUITE("findingform_refusal", {"version_and_unknown_word", t_version_and_unknown_word},
            {"model_slips_are_refused", t_model_slips_are_refused}, {"bad_base_patch_and_verdict", t_bad_base_patch_and_verdict},
            {"bad_paths_and_lines", t_bad_paths_and_lines}, {"hidden_signs_and_bad_why", t_hidden_signs_and_bad_why},
            {"twice_missing_and_count", t_twice_missing_and_count}, {"contradiction_and_after_end", t_contradiction_and_after_end},
            {"sixty_five_findings_are_refused", t_sixty_five_findings_are_refused}, {"exact_size_limit", t_exact_size_limit})

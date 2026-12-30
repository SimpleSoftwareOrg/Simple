#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/guardfiles_baseline.h"
#include "lib/ds/guardfiles/guardfiles_evscopes.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#define SCOPES                                                                                                        \
    "toml_lists limits.checked=shut limits.exempt=open limits.fragments=open legacy.roots=open libraries.*=open " \
    "application.*=free"
#define FIRST_ROW "1\t13\tcyclomatic-complexity\t//lib/base/core:buf_test\t"

enum { REAL_BYTES = 16384 };

typedef struct real_file {
    const char *way;
    core_str_t text;
} real_file;

static char g_before[REAL_BYTES];
static char g_after[REAL_BYTES];

static guardfiles_answer swapped(ctest_t *test, const real_file *real, const char *old, const char *new) {
    core_str_t head;
    core_str_t tail;
    core_buf_t before;
    core_buf_t after;
    (void)core_buf_init(&before, g_before, sizeof g_before);
    (void)core_buf_init(&after, g_after, sizeof g_after);
    CHECK(test, core_str_split_once(real->text, core_str_from_cstr(old), &head, &tail));
    core_buf_put_str(&before, real->text);
    core_buf_put_str(&after, head);
    core_buf_put_str(&after, core_str_from_cstr(new));
    core_buf_put_str(&after, tail);
    CHECK(test, !core_buf_overflow(&before) && !core_buf_overflow(&after));
    return guardfiles_kit_one(real->way, guardfiles_kit_file(core_buf_cstr(&before)), guardfiles_kit_file(core_buf_cstr(&after)));
}

static guardfiles_answer scopes(ctest_t *test, const char *old, const char *new) {
    const real_file real = {SCOPES, {(const char *)guardfiles_evscopes, guardfiles_evscopes_len}};
    return swapped(test, &real, old, new);
}

static guardfiles_answer baseline(ctest_t *test, const char *old, const char *new) {
    const real_file real = {"lines_open numbers=1,2", {(const char *)guardfiles_baseline, guardfiles_baseline_len}};
    return swapped(test, &real, old, new);
}

static void t_a_new_entry_in_checked_is_stricter(ctest_t *test) {
    CHECK_EQ_U64(test, scopes(test, "\"tools/dump\", ", "\"tools/dump\", \"tools/new\", "), GUARDFILES_STRICTER);
    CHECK_EQ_U64(test, scopes(test, "\"tools/dump\", ", ""), GUARDFILES_LOOSER);
}

static void t_a_new_entry_in_exempt_is_looser(ctest_t *test) {
    CHECK_EQ_U64(test, scopes(test, "\"lib/base\", \"lib/ds\", ", "\"lib/base\", \"lib/ds\", \"tools/new\", "), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, scopes(test, "\"lib/base\", \"lib/ds\", ", "\"lib/base\", "), GUARDFILES_STRICTER);
}

static void t_the_other_parts_of_the_scopes_follow_their_direction(ctest_t *test) {
    CHECK_EQ_U64(test, scopes(test, "\"lib/edge\", ", "\"lib/edge\",\n  \"lib/new\", "), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, scopes(test, "name = \"desk\"", "name = \"table\""), GUARDFILES_EQUAL);
    CHECK_EQ_U64(test, scopes(test, "allowed = 5", "allowed = 6"), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, scopes(test, "roots = []", "roots = [\"old\"]"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, scopes(test, "exempt = [\"gate\", ", "exempt = [\n  # why\n  \"gate\",\n  "), GUARDFILES_EQUAL);
}

static void t_a_higher_value_in_the_baseline_is_looser(ctest_t *test) {
    CHECK_EQ_U64(test, baseline(test, FIRST_ROW, "1\t14\tcyclomatic-complexity\t//lib/base/core:buf_test\t"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, baseline(test, FIRST_ROW, "2\t13\tcyclomatic-complexity\t//lib/base/core:buf_test\t"), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, baseline(test, FIRST_ROW, "1\t12\tcyclomatic-complexity\t//lib/base/core:buf_test\t"), GUARDFILES_STRICTER);
    CHECK_EQ_U64(test, baseline(test, FIRST_ROW, FIRST_ROW), GUARDFILES_EQUAL);
}

CTEST_SUITE("guardfiles_real",
            {"a_new_entry_in_checked_is_stricter", t_a_new_entry_in_checked_is_stricter},
            {"a_new_entry_in_exempt_is_looser", t_a_new_entry_in_exempt_is_looser},
            {"the_other_parts_of_the_scopes_follow_their_direction", t_the_other_parts_of_the_scopes_follow_their_direction},
            {"a_higher_value_in_the_baseline_is_looser", t_a_higher_value_in_the_baseline_is_looser})

#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/new/golden_listed.h"
#include "tools/parity/new/listed_case.h"
#include "tools/parity/new/tests/newkit.h"

enum { BODY_AT = 4 };

static void t_tools_list_and_initialize_equal_the_golden(ctest_t *test) {
    core_str_t golden = {(const char *)parity_golden_listed, parity_golden_listed_len};
    bool same;
    CHECK_EQ_I64(test, newkit_run((const char *)parity_listed_case), PARITY_NEW_OK);
    same = core_str_eq(core_str_from_cstr(newkit_transcript()), golden);
    if (!same) fprintf(stderr, "tools/list or initialize moved: run tools/parity/rerecord.sh listed and review the diff\n");
    CHECK(test, same);
}

static void t_a_signed_in_caller_is_listed_the_same_tools(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case listed\nat 1750000000\ntools/list -\ntools/list token:caller01\n"), PARITY_NEW_OK);
    CHECK(test, newkit_line_holds(1, "\"tools\":[{\"name\":\"calendar\""));
    CHECK_EQ_STR(test, newkit_line(1) + BODY_AT, newkit_line(2) + BODY_AT);
}

CTEST_SUITE("new_golden",
            {"tools_list_and_initialize_equal_the_golden", t_tools_list_and_initialize_equal_the_golden},
            {"a_signed_in_caller_is_listed_the_same_tools", t_a_signed_in_caller_is_listed_the_same_tools})

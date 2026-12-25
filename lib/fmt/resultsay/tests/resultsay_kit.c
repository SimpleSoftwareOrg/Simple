#include "lib/fmt/resultsay/tests/resultsay_kit.h"

#include <string.h>

#include "lib/fmt/resultsay/say_both_changed.h"
#include "lib/fmt/resultsay/say_compiler.h"
#include "lib/fmt/resultsay/say_five_files.h"
#include "lib/fmt/resultsay/say_green.h"
#include "lib/fmt/resultsay/say_green_again.h"
#include "lib/fmt/resultsay/say_not_on_latest.h"
#include "lib/fmt/resultsay/say_not_proven.h"
#include "lib/fmt/resultsay/say_pretends.h"
#include "lib/fmt/resultsay/say_quick.h"
#include "lib/fmt/resultsay/say_red_before.h"
#include "lib/fmt/resultsay/say_still_runs.h"
#include "lib/fmt/resultsay/say_tests.h"

enum {
    KIT_ROOM = RESULTSAY_BYTES + 1
};

typedef struct kit_text {
    const unsigned char *bytes;
    const size_t *length;
} kit_text;

static const kit_text kit_texts[RESULTSAY_KIT_CASES] = {
    {resultsay_say_green, &resultsay_say_green_len},
    {resultsay_say_compiler, &resultsay_say_compiler_len},
    {resultsay_say_tests, &resultsay_say_tests_len},
    {resultsay_say_green_again, &resultsay_say_green_again_len},
    {resultsay_say_still_runs, &resultsay_say_still_runs_len},
    {resultsay_say_quick, &resultsay_say_quick_len},
    {resultsay_say_five_files, &resultsay_say_five_files_len},
    {resultsay_say_not_on_latest, &resultsay_say_not_on_latest_len},
    {resultsay_say_both_changed, &resultsay_say_both_changed_len},
    {resultsay_say_red_before, &resultsay_say_red_before_len},
    {resultsay_say_not_proven, &resultsay_say_not_proven_len},
    {resultsay_say_pretends, &resultsay_say_pretends_len},
};

static char kit_buffer[KIT_ROOM];

core_str_t resultsay_kit_text(uint32_t number) {
    if (number >= RESULTSAY_KIT_CASES) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){(const char *)kit_texts[number].bytes, *kit_texts[number].length};
}

core_str_t resultsay_kit_say(const resultsay_result *result) {
    core_buf_t into;
    if (!core_buf_init(&into, kit_buffer, sizeof kit_buffer)) {
        return (core_str_t){NULL, 0};
    }
    if (!resultsay_write(&into, result)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&into);
}

resultsay_result resultsay_kit_base(void) {
    resultsay_result result;
    memset(&result, 0, sizeof result);
    result.judged.verdict = BUILDASK_RED;
    result.judged.reason = BUILDASK_NO_REASON;
    result.where = RESULTSAY_AS_JUDGED;
    result.engine_class = BUILDASK_JUDGE;
    result.edit = 7;
    result.edit_now = 7;
    result.version = 2201;
    return result;
}

testrows_row resultsay_kit_error(const char *file, uint32_t line, uint32_t column, const char *text) {
    testrows_row row;
    memset(&row, 0, sizeof row);
    row.what = TESTROWS_IS_ERROR;
    row.status = TESTROWS_FAIL;
    row.file = core_str_from_cstr(file);
    row.line = line;
    row.column = column;
    row.text = core_str_from_cstr(text);
    return row;
}

testrows_row resultsay_kit_test(const char *target, const char *name, const char *text) {
    testrows_row row;
    memset(&row, 0, sizeof row);
    row.what = TESTROWS_IS_TEST;
    row.status = TESTROWS_FAIL;
    row.target = core_str_from_cstr(target);
    row.name = core_str_from_cstr(name);
    row.text = core_str_from_cstr(text);
    return row;
}

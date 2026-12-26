#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/testrows/src/testrows_internal.h"

static bool is_head(core_str_t head) {
    size_t begin = testrows_starts(head, "<") ? core_str_find(head, core_str_from_cstr(">")) : 0u;
    for (size_t place = begin; place < head.len; place++) {
        if ((uint8_t)head.ptr[place] <= 0x20u) {
            return false;
        }
    }
    return begin < head.len;
}

bool testrows_sentence(const testrows_scan *scan, core_str_t line, testrows_told *told) {
    static const char *const signs[] = {": fatal error: ", ": error: "};
    if (testrows_starts(line, "error: ") || testrows_starts(line, "fatal error: ")) {
        testrows_untell(told);
        testrows_tell(scan, told, "", line);
        return true;
    }
    for (size_t turn = 0; turn < sizeof signs / sizeof signs[0]; turn++) {
        core_str_t head;
        core_str_t message;
        if (core_str_split_once(line, core_str_from_cstr(signs[turn]), &head, &message) && is_head(head)) {
            testrows_untell(told);
            testrows_tell(scan, told, "", testrows_place(scan, head, &told->spot) ? message : line);
            return true;
        }
    }
    return false;
}

bool testrows_compiler_line(testrows_scan *scan, core_str_t line, testrows_row *row) {
    if (!testrows_sentence(scan, line, &scan->told)) {
        return false;
    }
    testrows_row_begin(scan, row, TESTROWS_IS_ERROR, TESTROWS_FAIL);
    testrows_row_told(row, &scan->told);
    return true;
}

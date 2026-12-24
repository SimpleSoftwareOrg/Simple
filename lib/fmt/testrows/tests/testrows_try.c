#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/testrows/tests/testrows_kit.h"

#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

enum { TRY_HEAD = 2, TRY_TEXT = 8192, TRY_PIECES = 16, TRY_PARTS = 32, TRY_FINISH = 34 };

static const char *const parts[TESTROWS_COMPILER + 1][TRY_PARTS] = {
    [TESTROWS_TESTS] = {
        "{\"id\":\"k/a\",\"status\":\"pass\",\"asserts\":1,\"reason\":\"\"}\n", "{\"id\":\"k/b\",\"status\":\"fail\",\"reason\":\"",
        "{\"summary\":{\"total\":1,\"passed\":1}}\n", "{\"summary\":{\"total\":2,\"passed\":1}}\n", "{\"summary\":{", "\"total\":", "\"passed\":", "\"id\":",
        "\"status\":", "\"reason\":", "\"pass\"", "\"fail\"", "killed by signal 11; ", "exited ", "timeout after 10 s", "first: ", " at ", "a.c:3:4: ",
        "/work/slot-3/tree/", "\"}\n", "}", "{", "[", "]", ",", ":", "\n", "\"", "1", "null", "\xd0\xb6", "\\u00e9",
    },
    [TESTROWS_FUZZ] = {
        "pass\n", "fail rc=1\n", "fuzz: ", "-runs=2", " verdict: ", "pass", "fail rc=1", "\n", "reproducer: ", "crash-1", "oom-1", "timeout-1", "leak-1", " ",
        "==PID==ERROR: ", "a.c:3:4: runtime error: ", " #0 0xADDR in ", "#", " in ", "pour a.c:3:4", "pour a.c", "/work/slot-3/tree/", "SUMMARY: ", ":", "7",
        "\xd0\xb6", "x", "ERROR: ", "fuzz: x verdict: pass\n", "fuzz: x verdict: fail rc=1\n", "./", "fail ",
    },
    [TESTROWS_REPORT] = {
        "{\"success\":true,\"truncated\":false,\"results\":{", "{\"success\":false,\"truncated\":false,\"results\":{", "\"a\":{\"success\":\"SUCCESS\"}",
        "\"b\":{\"success\":\"FAIL\",\"errors\":[", "{\"message_content\":\"1\",\"category\":\"c\",\"identifier\":\"i\"}", "]}", "},\"strings\":{",
        "\"1\":\"a.c:3:4: error: x\"", "\"2\":\"", "}}", "}", "{", "[", "]", ",", ":", "\"errors\":", "\"results\":", "\"strings\":", "\"success\":",
        "\"truncated\":", "\"owner\":\"b (p)\"", "\"stderr_content\":\"2\"", "\"category\":", "\"", "true", "false", "null", "1", "\n", "x",
        "{\"owner\":\"b (p)\",\"stderr_content\":\"1\"}",
    },
    [TESTROWS_CHECKS] = {
        "{\"check\":\"c\",\"version\":\"" HASH "\",\"ms\":1,\"said\":\"green\"}\n", "{\"check\":\"c\",\"version\":\"" HASH "\",\"ms\":1,\"said\":", "\"red\"",
        "\"green\"", "\"nothing\"", "\"did_not_run\"", ",\"findings\":[", "{\"key\":\"" HASH "\",\"rule\":\"r\",\"file\":\"a.c\"}", "{\"key\":\"" HASH "\"}",
        "{\"key\":\"1\"}", "]}\n", "}\n", "}", "{", "[", "]", ",", ":", "\n", "\"check\":", "\"version\":", "\"said\":", "\"ms\":", "\"rule\":", "\"file\":",
        "\"function\":", "\"", "1", "1.5", "null", "\"" HASH "\"", "x",
    },
    [TESTROWS_COMPILER] = {
        "a.c:3:4: error: x\n", "a.c:3:4: fatal error: 'b.h' file not found\n", "a.c", ":3", ":4", ": error: ", ": fatal error: ", ": warning: ", ": note: ",
        "\n", " ", "/work/slot-3/tree/", "./", "ld.lld", "clang", "x", "\xd0\xb6", "\xe2\x82\xac", ":", "4294967296", "In file included from ", " 3 | ", "|",
        "^", "\t", "\r", "error", ": ", "a:1:2", "/", "0", "\"a.c:1:2: error: no\"",
    },
};

static char try_text[TRY_TEXT];
static char try_whole[TESTROWS_KIT_WHOLE];
static char try_split[TESTROWS_KIT_WHOLE];
static testrows_scan try_scan;

typedef struct tally {
    uint64_t rows;
    uint64_t targets;
    uint64_t passes;
    bool ended;
} tally;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t made_text(testrows_form form, bool from_parts, core_str_t bytes) {
    core_buf_t into;
    if (!from_parts) {
        return bytes;
    }
    require(core_buf_init(&into, try_text, sizeof try_text));
    for (size_t place = 0; place < bytes.len && !core_buf_overflow(&into); place++) {
        core_buf_put_str(&into, core_str_from_cstr(parts[form][(uint8_t)bytes.ptr[place] % TRY_PARTS]));
    }
    return core_buf_str(&into);
}

static void count_row(tally *count, const testrows_row *row) {
    require(!count->ended);
    require(row->what >= TESTROWS_IS_TEST && row->what <= TESTROWS_IS_END);
    require(row->status >= TESTROWS_PASS && row->status < TESTROWS_LEFT_OUT);
    require(row->text.len <= TESTROWS_TEXT_BYTES && row->name.len <= TESTROWS_NAME_BYTES && row->file.len <= TESTROWS_FILE_BYTES);
    require(row->keys.len == (size_t)row->key_count * TESTROWS_HEX && row->key_count <= row->findings);
    count->ended = row->what == TESTROWS_IS_END;
    require(!count->ended || row->status == TESTROWS_NOT_RUN);
    count->rows++;
    count->targets += row->what == TESTROWS_IS_TARGET ? 1u : 0u;
    count->passes += row->status == TESTROWS_PASS ? 1u : 0u;
}

static tally count_rows(testrows_form form, core_str_t text) {
    tally count = {0, 0, 0, false};
    testrows_row row;
    uint32_t turns = 0;
    require(testrows_begin(&try_scan, form, testrows_kit_given()));
    while (testrows_feed(&try_scan, &text, &row)) {
        count_row(&count, &row);
    }
    while (testrows_finish(&try_scan, &row)) {
        count_row(&count, &row);
        turns++;
    }
    require(turns <= TRY_FINISH);
    return count;
}

static void require_rows(testrows_form form, core_str_t text) {
    tally count = count_rows(form, text);
    require(count.ended || count.rows > 0u || form == TESTROWS_COMPILER);
    require(count.passes == 0u || form != TESTROWS_COMPILER);
    require(count.passes == 0u || form != TESTROWS_FUZZ || core_str_starts_with(text, core_str_from_cstr("pass\n")));
    require(count.ended || count.targets > 0u || form != TESTROWS_REPORT);
}

void testrows_kit_try(testrows_form form, const uint8_t *data, size_t size) {
    core_buf_t whole;
    core_buf_t split;
    core_str_t text;
    if (size < TRY_HEAD || size > TRY_TEXT) {
        return;
    }
    text = made_text(form, (data[0] & 1u) != 0u, (core_str_t){(const char *)data + TRY_HEAD, size - TRY_HEAD});
    require_rows(form, text);
    require(core_buf_init(&whole, try_whole, sizeof try_whole) && core_buf_init(&split, try_split, sizeof try_split));
    testrows_kit_put(&whole, form, text, TRY_TEXT);
    testrows_kit_put(&split, form, text, 1u + (size_t)data[1] % TRY_PIECES);
    require(core_str_eq(core_buf_str(&whole), core_buf_str(&split)));
}

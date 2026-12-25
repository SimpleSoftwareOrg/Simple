#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_FUZZ_BIG = 1000000,
    SHRUN_FUZZ_BUF = 4096
};

typedef struct shrun_fuzz_src {
    const uint8_t *data;
    size_t size;
    size_t spot;
} shrun_fuzz_src;

static shrun_kit_said g_first;
static shrun_kit_said g_second;
static char g_line[SHRUN_FUZZ_BUF];
static char g_wrapped[SHRUN_FUZZ_BUF + 8];
static size_t g_len;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t fuzz_next(shrun_fuzz_src *src) {
    if (src->spot >= src->size) return 0;
    uint8_t value = src->data[src->spot];
    src->spot++;
    return value;
}

static void fuzz_put(const char *text) {
    size_t len = strlen(text);
    if (len > sizeof g_line - 1u - g_len) return;
    memcpy(g_line + g_len, text, len);
    g_len += len;
    g_line[g_len] = 0;
}

static void fuzz_atom(shrun_fuzz_src *src) {
    static const char *const atoms[] = {
        "a.txt", "b.txt", "x1", "nope", "lib/one.c", "a", "b", "$A", "\"$A\"", "$B", "${B}c", "$f", "\"$f\"", "$?",
        "*.txt", "x?", "x[1-5]", "lib/*", "*/*.c", "{a,b}.txt", "{x1,x{2,3}}", "q", "a$B", "$B$A", "l*/", "${A}{1,2}", "lib*/*", "./x*",
    };
    fuzz_put(atoms[fuzz_next(src) % (sizeof atoms / sizeof atoms[0])]);
}

static void fuzz_text(shrun_fuzz_src *src) {
    size_t count = fuzz_next(src) % 4u;
    for (size_t index = 0; index < count; index++) {
        if (index != 0) fuzz_put(" ");
        fuzz_atom(src);
    }
}

static void fuzz_redirect(shrun_fuzz_src *src, bool last) {
    static const char *const full_red[] = {
        "", "", "", "", "", "", "", " > n", " >> n", " > m",
        " >> a.txt", " > nope/n", " > lib", " 2> e", " 2>&1", " > n 2>&1", " 2>&1 > n", " > n 2> e",
    };
    static const char *const pipe_red[] = {"", "", " 2>&1", " 2>/dev/null"};
    if (last) fuzz_put(full_red[fuzz_next(src) % (sizeof full_red / sizeof full_red[0])]);
    else fuzz_put(pipe_red[fuzz_next(src) % (sizeof pipe_red / sizeof pipe_red[0])]);
}

static void fuzz_line(shrun_fuzz_src *src, size_t depth, bool last);

static void fuzz_form(shrun_fuzz_src *src, size_t depth, bool last, uint8_t pick) {
    if (pick == 7u) {
        fuzz_put("( ");
        fuzz_line(src, depth - 1u, last);
        fuzz_put(" )");
    } else if (pick == 8u) {
        fuzz_put("for f in ");
        fuzz_text(src);
        fuzz_put("; do ");
        fuzz_line(src, depth - 1u, last);
        fuzz_put("; done");
    } else {
        fuzz_put("if ");
        fuzz_line(src, depth - 1u, last);
        fuzz_put("; then ");
        fuzz_line(src, depth - 1u, last);
        fuzz_put("; fi");
    }
    fuzz_redirect(src, last);
}

static void fuzz_command(shrun_fuzz_src *src, size_t depth, bool last) {
    static const char *const assigns[] = {"A=1", "A='a  b'", "A=", "B='*.txt'", "B=$A", "A=$?", "B=\"$A $B\"", "f=x"};
    static const char *const simple[] = {"true", "false", "fail oops", "fail oops 2>&1", "fail oops 2>/dev/null"};
    uint8_t pick = fuzz_next(src) % 10u;
    if (pick < 3u) {
        fuzz_put("echo ");
        fuzz_text(src);
        fuzz_redirect(src, last);
    } else if (pick == 3u) {
        fuzz_put("cat ");
        fuzz_atom(src);
        fuzz_put(" ");
        fuzz_text(src);
        fuzz_redirect(src, last);
    } else if (pick == 4u) {
        fuzz_put(simple[fuzz_next(src) % (sizeof simple / sizeof simple[0])]);
    } else if (pick == 5u && last) {
        fuzz_put(fuzz_next(src) % 2u == 0 ? "rm x1" : "rm n");
    } else if (pick == 6u || depth == 0) {
        fuzz_put(assigns[fuzz_next(src) % (sizeof assigns / sizeof assigns[0])]);
    } else {
        fuzz_form(src, depth, last, pick);
    }
}

static void fuzz_pipe(shrun_fuzz_src *src, size_t depth, bool last) {
    size_t stages = 1u + (fuzz_next(src) % 3u);
    if (fuzz_next(src) % 5u == 0) fuzz_put("! ");
    for (size_t index = 0; index < stages; index++) {
        if (index != 0) fuzz_put(" | ");
        fuzz_command(src, depth, last && stages == 1u && index + 1u == stages);
    }
}

static void fuzz_line(shrun_fuzz_src *src, size_t depth, bool last) {
    static const char *const joins[] = {"; ", " && ", " || "};
    size_t count = 1u + (fuzz_next(src) % 3u);
    fuzz_pipe(src, depth, last);
    for (size_t index = 1; index < count; index++) {
        fuzz_put(joins[fuzz_next(src) % 3u]);
        fuzz_pipe(src, depth, last);
    }
}

static void fuzz_same(const shrun_kit_said *left, const shrun_kit_said *right) {
    fuzz_require(left->answer == right->answer);
    if (left->answer != SHRUN_DONE) return;
    fuzz_require(left->exit_code == right->exit_code);
    fuzz_require(left->output_length == right->output_length && left->errors_length == right->errors_length);
    fuzz_require(left->changes_length == right->changes_length);
    fuzz_require(memcmp(left->output, right->output, left->output_length) == 0);
    fuzz_require(memcmp(left->errors, right->errors, left->errors_length) == 0);
    fuzz_require(memcmp(left->changes, right->changes, left->changes_length) == 0);
}

static void fuzz_raw(const uint8_t *data, size_t size) {
    size_t budget = 1u + (data[0] % 255u);
    fuzz_require(shrun_kit_open());
    if (size - 1u >= sizeof g_line) return;
    memcpy(g_line, data + 1u, size - 1u);
    g_line[size - 1u] = 0;
    shrun_kit_run(g_line, budget, &g_first);
    fuzz_require(g_first.answer == SHRUN_DONE || g_first.answer == SHRUN_NOT_OURS || g_first.answer == SHRUN_STOPPED);
    fuzz_require(g_first.turns <= SHRUN_KIT_TURNS);
    fuzz_require(g_first.answer == SHRUN_DONE || g_first.zero_changes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    shrun_fuzz_src src = {data, size, 1};
    if (size == 0) return 0;
    if ((data[0] & 1u) == 0) {
        fuzz_raw(data, size);
        return 0;
    }
    g_len = 0;
    g_line[0] = 0;
    fuzz_put("A=1; B='x y'; f=z; ");
    fuzz_line(&src, 2, true);
    fuzz_put("; echo $A $B $?");
    fuzz_require(shrun_kit_open());
    shrun_kit_run(g_line, 1, &g_first);
    fuzz_require(g_first.answer == SHRUN_DONE || g_first.answer == SHRUN_NOT_OURS || g_first.answer == SHRUN_STOPPED);
    fuzz_require(g_first.answer == SHRUN_DONE || g_first.zero_changes);
    fuzz_require(shrun_kit_open());
    shrun_kit_run(g_line, SHRUN_FUZZ_BIG, &g_second);
    fuzz_same(&g_first, &g_second);
    if (g_first.answer != SHRUN_DONE) return 0;
    g_wrapped[0] = '(';
    g_wrapped[1] = ' ';
    memcpy(g_wrapped + 2, g_line, g_len);
    memcpy(g_wrapped + 2 + g_len, " )", 3);
    fuzz_require(shrun_kit_open());
    shrun_kit_run(g_wrapped, SHRUN_FUZZ_BIG, &g_second);
    if (g_second.answer == SHRUN_DONE) fuzz_same(&g_first, &g_second);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char g_model[SHWRITE_INPUT + 1];
static char g_hay[4097];
static char g_word_old[16];
static char g_word_new[32];
static shwrite_said g_fuzz_said;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static size_t count_headers(core_str_t input) {
    size_t count = 0;
    bool line_start = true;
    for (size_t pos = 0; pos < input.len; pos++) {
        if (line_start && input.len - pos >= 4 && memcmp(input.ptr + pos, "=== ", 4) == 0) count++;
        line_start = input.ptr[pos] == '\n';
    }
    return count;
}

static core_str_t short_path(core_str_t raw) {
    if (core_str_starts_with(raw, core_str_from_cstr("/tree/"))) raw = (core_str_t){raw.ptr + 6, raw.len - 6u};
    while (core_str_starts_with(raw, core_str_from_cstr("./"))) raw = (core_str_t){raw.ptr + 2, raw.len - 2u};
    return raw;
}

static core_str_t read_back(core_str_t rest, const shwrite_change *change) {
    fuzz_require(change->kind == SHWRITE_FILE && core_str_starts_with(rest, core_str_from_cstr("=== ")));
    const char *found = memchr(rest.ptr, '\n', rest.len);
    size_t end = found == NULL ? rest.len : (size_t)(found - rest.ptr);
    size_t body = found == NULL ? end : end + 1u;
    fuzz_require(core_str_eq(short_path((core_str_t){rest.ptr + 4, end - 4u}), change->path));
    fuzz_require(rest.len - body >= change->content.len);
    fuzz_require(core_str_eq((core_str_t){rest.ptr + body, change->content.len}, change->content));
    body += change->content.len;
    return (core_str_t){rest.ptr + body, rest.len - body};
}

static void fuzz_write(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    const shwrite_kit_state *state = shwrite_kit_ask_str("write", input);
    fuzz_require(state->sound);
    if (state->answer == SHWRITE_REFUSED) {
        fuzz_require(state->list->count == 0 && state->said.length > 0);
        return;
    }
    fuzz_require(state->answer == SHWRITE_DONE);
    fuzz_require(state->list->count == count_headers(input));
    core_str_t rest = input;
    for (size_t index = 0; index < state->list->count; index++) rest = read_back(rest, &state->list->changes[index]);
    fuzz_require(rest.len == 0);
}

static size_t model_replace(core_str_t text, core_str_t old_str, core_str_t new_str, bool all) {
    core_buf_t out;
    fuzz_require(core_buf_init(&out, g_model, sizeof g_model));
    size_t count = 0;
    size_t copied = 0;
    for (size_t pos = 0; pos + old_str.len <= text.len; pos++) {
        if (memcmp(text.ptr + pos, old_str.ptr, old_str.len) != 0) continue;
        count++;
        if (all) {
            core_buf_put(&out, text.ptr + copied, pos - copied);
            core_buf_put_str(&out, new_str);
            copied = pos + old_str.len;
            pos += old_str.len - 1u;
        }
    }
    if (all) core_buf_put_str(&out, (core_str_t){text.ptr + copied, text.len - copied});
    return count;
}

static void verify_replace(const shwrite_list *list, shwrite_answer ans, size_t expected, bool all) {
    bool should_pass = all ? (expected > 0) : (expected == 1);
    fuzz_require(ans == (should_pass ? SHWRITE_DONE : SHWRITE_REFUSED));
    if (!should_pass) {
        fuzz_require(list->count == 0);
        return;
    }
    fuzz_require(list->count == 1);
    if (all) fuzz_require(core_str_eq(list->changes[0].content, (core_str_t){g_model, strlen(g_model)}));
}

static void check_replace_mode(core_str_t hay, core_str_t old_str, core_str_t new_str, bool all) {
    shwrite_list *list = shwrite_kit_list();
    core_str_t words[6] = {
        core_str_from_cstr("replace"),
        all ? core_str_from_cstr("--all") : core_str_from_cstr("f"),
        all ? core_str_from_cstr("f") : core_str_from_cstr("--"),
        all ? core_str_from_cstr("--") : old_str,
        all ? old_str : new_str,
        all ? new_str : core_str_from_cstr(""),
    };
    shwrite_call call = {.words = words, .count = all ? 6 : 5, .place = {"/tree", 5}, .tree = shwrite_kit_port()};
    size_t expected = model_replace(hay, old_str, new_str, all);
    verify_replace(list, shwrite_run(&call, list, &g_fuzz_said), expected, all);
}

static void fuzz_replace(const uint8_t *data, size_t size) {
    if (size < 3) return;
    size_t old_len = (data[0] % 8u) + 1u;
    size_t new_len = data[1] % 16u;
    if (size < 2u + old_len + new_len) return;
    memcpy(g_word_old, data + 2, old_len);
    memcpy(g_word_new, data + 2u + old_len, new_len);
    size_t hay_len = size - 2u - old_len - new_len;
    memcpy(g_hay, data + 2u + old_len + new_len, hay_len);
    g_hay[hay_len] = '\0';
    if (memchr(g_word_old, '\0', old_len) != NULL || memchr(g_word_new, '\0', new_len) != NULL) return;
    if (memchr(g_hay, '\0', hay_len) != NULL) return;
    core_str_t old_str = {g_word_old, old_len};
    core_str_t new_str = {g_word_new, new_len};
    if (core_str_eq(old_str, new_str)) return;
    fuzz_require(shwrite_kit_set("f", TREEROWS_PLAIN, g_hay));
    check_replace_mode((core_str_t){g_hay, hay_len}, old_str, new_str, false);
    check_replace_mode((core_str_t){g_hay, hay_len}, old_str, new_str, true);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 4096) size = 4096;
    fuzz_require(shwrite_kit_usual());
    fuzz_write(data, size);
    fuzz_replace(data, size);
    return 0;
}

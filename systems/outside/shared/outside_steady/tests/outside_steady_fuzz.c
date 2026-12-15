#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/shared/outside_steady/tests/steadyfx.h"

enum { HEADER = 4, ROWS_MAX = 4096, WAYS = 4, NUMBERS = 8, WIDE = 256 };

typedef struct fuzz_seen {
    const unsigned char *given;
    size_t given_len;
    const unsigned char *settled;
    size_t settled_len;
} fuzz_seen;

static const char *const NUMBER_TEXTS[NUMBERS] = {"0", "0.2431", "12", "1.5e-3", "7E+2", "100000.25", "3", "0.1"};
static unsigned char g_given[STEADYFX_BYTES];
static unsigned char g_settled[STEADYFX_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool value_byte(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || byte == '.' || byte == '-' || byte == '+' || byte == 'e' || byte == 'E';
}

static size_t last_after(const fuzz_seen *seen, const char *name) {
    size_t len = strlen(name);
    size_t found = 0;
    for (size_t place = 0; place + len <= seen->given_len; place++) {
        if (memcmp(&seen->given[place], name, len) == 0) found = place + len;
    }
    require(found != 0);
    return found;
}

static size_t value_end(const fuzz_seen *seen, size_t from) {
    size_t end = from;
    while (end < seen->given_len && value_byte(seen->given[end])) end++;
    require(end > from);
    return end;
}

static void same_run(const fuzz_seen *seen, size_t from, size_t into, size_t len) {
    require(from + len <= seen->given_len && into + len <= seen->settled_len);
    require(memcmp(&seen->given[from], &seen->settled[into], len) == 0);
}

static void check_values(const fuzz_seen *seen, const size_t *values, size_t count) {
    size_t from = 0;
    size_t into = 0;
    for (size_t index = 0; index < count; index++) {
        same_run(seen, from, into, values[index] - from);
        into += values[index] - from;
        require(into < seen->settled_len && seen->settled[into] == '0');
        into++;
        from = value_end(seen, values[index]);
    }
    same_run(seen, from, into, seen->given_len - from);
    require(into + seen->given_len - from == seen->settled_len);
}

static bool settled(fuzz_seen *seen, steadyfx_fn settle) {
    memcpy(g_settled, seen->given, seen->given_len);
    seen->settled = g_settled;
    seen->settled_len = settle(g_settled, seen->given_len);
    require(seen->settled_len <= seen->given_len);
    return seen->settled_len != seen->given_len || memcmp(g_settled, seen->given, seen->given_len) != 0;
}

static void check_both(const unsigned char *given, size_t len) {
    fuzz_seen seen = {.given = given, .given_len = len};
    size_t values[2];
    if (settled(&seen, outside_steady_icash)) {
        values[0] = strlen("{\"nonce\":\"");
        check_values(&seen, values, 1);
    }
    if (settled(&seen, outside_steady_d1)) {
        values[0] = last_after(&seen, "\"sql_duration_ms\":");
        values[1] = last_after(&seen, "\"duration\":");
        check_values(&seen, values, 2);
    }
}

static void build(steadyfx_text *text, const uint8_t *head, const char *rows) {
    const char *first = NUMBER_TEXTS[head[1] % NUMBERS];
    if (head[0] % 2u == 0) steadyfx_icash(text, "1765800000", rows);
    else steadyfx_d1(text, rows, first, NUMBER_TEXTS[(head[1] / NUMBERS) % NUMBERS]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char rows[ROWS_MAX + 1];
    static steadyfx_text text;
    size_t len;
    if (size < HEADER) return 0;
    text.len = 0;
    len = size - HEADER < ROWS_MAX ? size - HEADER : ROWS_MAX;
    memcpy(g_given, data + HEADER, len);
    check_both(g_given, len);
    memcpy(rows, data + HEADER, len);
    rows[len] = '\0';
    build(&text, data, rows);
    memcpy(g_given, text.bytes, text.len);
    check_both(g_given, text.len);
    if (data[0] / 2u % WAYS == 0) return 0;
    g_given[((size_t)data[2] * WIDE + data[3]) % text.len] ^= (unsigned char)(data[0] | 1u);
    check_both(g_given, text.len);
    return 0;
}

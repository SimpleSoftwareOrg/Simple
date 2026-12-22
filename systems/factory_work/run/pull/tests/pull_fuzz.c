#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/pull/pull.h"

enum { FORMAT_MAX = 48 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const merges[] = {"", " MERGEABLE", " CONFLICTING", " UNKNOWN"};

static void require(bool holds) {
    if (!holds) abort();
}

static size_t put_number(uint16_t value, unsigned char *out, size_t used) {
    static const unsigned char digits[] = "0123456789";
    unsigned char reversed[5];
    uint32_t rest = value;
    size_t count = 0;
    do {
        reversed[count] = digits[rest % 10u];
        rest /= 10u;
        count++;
    } while (rest != 0u);
    for (size_t index = 0; index < count; index++) out[used + index] = reversed[count - 1u - index];
    return used + count;
}

static size_t format_state(const pull_state *state, unsigned char *out) {
    const char *name = state->state == PULL_OPEN ? "OPEN " : state->state == PULL_MERGED ? "MERGED " : "CLOSED ";
    size_t used = strlen(name);
    memcpy(out, name, used);
    used = put_number(state->total, out, used);
    out[used++] = ' ';
    used = put_number(state->passed, out, used);
    out[used++] = ' ';
    used = put_number(state->pending, out, used);
    memcpy(out + used, merges[state->merge], strlen(merges[state->merge]));
    return used + strlen(merges[state->merge]);
}

static bool state_all_zero(const pull_state *state) {
    static const pull_state zero;
    return memcmp(state, &zero, sizeof zero) == 0;
}

static void check_accepted(const uint8_t *data, size_t size, const pull_state *state) {
    unsigned char text[FORMAT_MAX];
    size_t raw = size;
    size_t printed;
    require(state->state >= PULL_OPEN && state->state <= PULL_CLOSED && state->merge <= PULL_MERGE_UNKNOWN);
    uint32_t used = state->passed;
    used += state->pending;
    require(state->total <= PULL_COUNT_MAX && state->passed <= PULL_COUNT_MAX);
    require(state->failed <= PULL_COUNT_MAX && state->pending <= PULL_COUNT_MAX);
    require(used <= state->total);
    require(state->failed == state->total - state->passed - state->pending);
    if (raw > 0u && data[raw - 1u] == (unsigned char)'\n') raw--;
    printed = format_state(state, text);
    require(printed == raw);
    require(memcmp(text, data, raw) == 0);
    text[printed] = '\n';
    pull_state again;
    require(pull_read(text, printed + 1u, &again));
    require(pull_same(state, &again) && state->merge == again.merge);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pull_state state;
    if (!pull_read(data, size, &state)) {
        require(state_all_zero(&state));
        return 0;
    }
    check_accepted(data, size, &state);
    return 0;
}

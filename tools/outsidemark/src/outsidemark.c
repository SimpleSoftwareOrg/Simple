#include "tools/outsidemark/outsidemark.h"

#include <limits.h>
#include <string.h>

#include "lib/mod/resilience/catalog/resilience_checks.h"

typedef struct mark_part {
    const char *text;
    size_t length;
} mark_part;

static bool is_small_letter(char sign) {
    return sign >= 'a' && sign <= 'z';
}

static bool is_set_char(char sign) {
    return is_small_letter(sign) || (sign >= '0' && sign <= '9') || sign == '-';
}

static bool pack_set_name(const char *text, size_t length, char out[RESILIENCE_SET_BYTES]) {
    memset(out, 0, RESILIENCE_SET_BYTES);
    if (length == 0 || length > RESILIENCE_SET_BYTES) return false;
    if (!is_small_letter(text[0])) return false;
    for (size_t index = 1; index < length; index++) {
        if (!is_set_char(text[index])) return false;
    }
    memcpy(out, text, length);
    return true;
}

static bool part_eq(mark_part part, const char *word) {
    size_t want = strlen(word);
    return part.length == want && memcmp(part.text, word, want) == 0;
}

static bool split_fields(const char *line, size_t length, mark_part parts[OUTSIDEMARK_FIELD_COUNT]) {
    size_t start = 0;
    size_t found = 0;
    for (size_t index = 0; index <= length; index++) {
        bool at_end = index == length;
        if (!at_end && line[index] != ' ') continue;
        if (found >= OUTSIDEMARK_FIELD_COUNT || index == start) return false;
        parts[found].text = line + start;
        parts[found].length = index - start;
        found++;
        start = index + 1u;
    }
    return found == OUTSIDEMARK_FIELD_COUNT;
}

static bool parse_seconds(mark_part part, int64_t *micros) {
    int64_t limit = INT64_MAX / OUTSIDEMARK_MICROS_PER_S;
    int64_t acc = 0;
    if (part.length == 0 || (part.length > 1u && part.text[0] == '0')) return false;
    for (size_t index = 0; index < part.length; index++) {
        char sign = part.text[index];
        int64_t digit = 0;
        if (sign < '0' || sign > '9') return false;
        digit = sign - '0';
        if (acc > (limit - digit) / 10) return false;
        acc = acc * 10 + digit;
    }
    *micros = acc * OUTSIDEMARK_MICROS_PER_S;
    return true;
}

static bool parse_bytes(mark_part part, uint64_t *bytes) {
    int64_t limit = INT64_MAX;
    int64_t acc = 0;
    if (part.length == 0 || (part.length > 1u && part.text[0] == '0')) return false;
    for (size_t index = 0; index < part.length; index++) {
        char sign = part.text[index];
        int64_t digit = 0;
        if (sign < '0' || sign > '9') return false;
        digit = sign - '0';
        if (acc > (limit - digit) / 10) return false;
        acc = acc * 10 + digit;
    }
    memcpy(bytes, &acc, sizeof acc);
    return true;
}

static bool parse_outcome(mark_part part, uint8_t *outcome) {
    if (part_eq(part, "ok")) {
        *outcome = RESILIENCE_OUTSIDE_OK;
        return true;
    }
    if (part_eq(part, "failed")) {
        *outcome = RESILIENCE_OUTSIDE_FAILED;
        return true;
    }
    if (part_eq(part, "open")) {
        *outcome = RESILIENCE_OUTSIDE_OPEN;
        return true;
    }
    return false;
}

static bool parse_equal(mark_part part, uint8_t *equal) {
    if (part_eq(part, "none")) {
        *equal = RESILIENCE_RESTORE_NEVER;
        return true;
    }
    if (part_eq(part, "equal")) {
        *equal = RESILIENCE_RESTORE_EQUAL;
        return true;
    }
    if (part_eq(part, "differs")) {
        *equal = RESILIENCE_RESTORE_DIFFERS;
        return true;
    }
    return false;
}

static outsidemark_rc finish_error(outsidemark_result *result, outsidemark_rc code) {
    memset(&result->seen, 0, sizeof result->seen);
    result->code = code;
    return code;
}

static outsidemark_rc parse_numbers(const mark_part parts[OUTSIDEMARK_FIELD_COUNT], resilience_outside_seen *seen) {
    if (!parse_seconds(parts[3], &seen->taken_us)) return OUTSIDEMARK_BAD_NUMBER;
    if (!parse_bytes(parts[4], &seen->bytes)) return OUTSIDEMARK_BAD_NUMBER;
    if (!parse_seconds(parts[5], &seen->oldest_us)) return OUTSIDEMARK_BAD_NUMBER;
    if (!parse_seconds(parts[6], &seen->restored_us)) return OUTSIDEMARK_BAD_NUMBER;
    return OUTSIDEMARK_OK;
}

static outsidemark_rc parse_parts(const outsidemark_sets *sets, const mark_part parts[OUTSIDEMARK_FIELD_COUNT],
                                  outsidemark_result *result) {
    outsidemark_rc num_rc;
    if (!part_eq(parts[0], "outside1")) return finish_error(result, OUTSIDEMARK_BAD_MAGIC);
    if (!pack_set_name(parts[1].text, parts[1].length, result->seen.set)) {
        return finish_error(result, OUTSIDEMARK_BAD_SET);
    }
    if (!outsidemark_sets_has(sets, result->seen.set)) {
        memcpy(result->bad_set, result->seen.set, RESILIENCE_SET_BYTES);
        result->bad_set[RESILIENCE_SET_BYTES] = '\0';
        return finish_error(result, OUTSIDEMARK_UNKNOWN_SET);
    }
    if (!parse_outcome(parts[2], &result->seen.outcome)) return finish_error(result, OUTSIDEMARK_BAD_OUTCOME);
    num_rc = parse_numbers(parts, &result->seen);
    if (num_rc != OUTSIDEMARK_OK) return finish_error(result, num_rc);
    if (!parse_equal(parts[7], &result->seen.equal)) return finish_error(result, OUTSIDEMARK_BAD_EQUAL);
    if (!resilience_outside_seen_sound(&result->seen)) return finish_error(result, OUTSIDEMARK_UNSOUND);
    result->code = OUTSIDEMARK_OK;
    return OUTSIDEMARK_OK;
}

void outsidemark_sets_init(outsidemark_sets *sets) {
    if (sets == NULL) return;
    memset(sets, 0, sizeof *sets);
}

bool outsidemark_sets_add(outsidemark_sets *sets, const char *name) {
    char packed[RESILIENCE_SET_BYTES];
    if (sets == NULL || name == NULL) return false;
    if (sets->count >= OUTSIDEMARK_MAX_SETS) return false;
    if (!pack_set_name(name, strlen(name), packed)) return false;
    if (outsidemark_sets_has(sets, packed)) return false;
    memcpy(sets->names[sets->count], packed, RESILIENCE_SET_BYTES);
    sets->count++;
    return true;
}

bool outsidemark_sets_has(const outsidemark_sets *sets, const char set[RESILIENCE_SET_BYTES]) {
    if (sets == NULL) return false;
    for (uint32_t index = 0; index < sets->count; index++) {
        if (memcmp(sets->names[index], set, RESILIENCE_SET_BYTES) == 0) return true;
    }
    return false;
}

outsidemark_rc outsidemark_read(const outsidemark_sets *sets, const char *line, size_t length,
                                outsidemark_result *result) {
    mark_part parts[OUTSIDEMARK_FIELD_COUNT];
    if (result == NULL) return OUTSIDEMARK_ARG;
    memset(result, 0, sizeof *result);
    if (sets == NULL || line == NULL) return finish_error(result, OUTSIDEMARK_ARG);
    if (length > OUTSIDEMARK_MAX_LINE_BYTES) return finish_error(result, OUTSIDEMARK_TOO_LONG);
    if (length > 0 && line[length - 1u] == '\n') length--;
    if (length == 0) return finish_error(result, OUTSIDEMARK_EMPTY);
    if (!split_fields(line, length, parts)) return finish_error(result, OUTSIDEMARK_BAD_FIELDS);
    return parse_parts(sets, parts, result);
}

static const char *const rc_names[] = {
    [OUTSIDEMARK_OK] = "ok",
    [OUTSIDEMARK_ARG] = "bad argument",
    [OUTSIDEMARK_EMPTY] = "empty line",
    [OUTSIDEMARK_TOO_LONG] = "line too long",
    [OUTSIDEMARK_BAD_MAGIC] = "bad header",
    [OUTSIDEMARK_BAD_FIELDS] = "wrong field count",
    [OUTSIDEMARK_BAD_SET] = "invalid set name",
    [OUTSIDEMARK_UNKNOWN_SET] = "unknown set",
    [OUTSIDEMARK_BAD_OUTCOME] = "invalid outcome",
    [OUTSIDEMARK_BAD_NUMBER] = "invalid number",
    [OUTSIDEMARK_BAD_EQUAL] = "invalid equal",
    [OUTSIDEMARK_UNSOUND] = "unsound record",
};

const char *outsidemark_rc_name(outsidemark_rc code) {
    size_t count = sizeof rc_names / sizeof rc_names[0];
    size_t slot = code;
    if (code < OUTSIDEMARK_OK || slot >= count) return "unknown error";
    return rc_names[slot];
}

static size_t put_text(char *buffer, size_t room, size_t used, const char *text) {
    size_t length = strlen(text);
    size_t copy = 0;
    if (room == 0 || used + 1u >= room) return used;
    copy = room - 1u - used;
    if (length < copy) copy = length;
    memcpy(buffer + used, text, copy);
    buffer[used + copy] = '\0';
    return used + copy;
}

size_t outsidemark_explain(const outsidemark_result *result, char *buffer, size_t room) {
    size_t used = 0;
    if (buffer == NULL || room == 0) return 0;
    buffer[0] = '\0';
    if (result == NULL) return 0;
    used = put_text(buffer, room, used, outsidemark_rc_name(result->code));
    if (result->code == OUTSIDEMARK_UNKNOWN_SET && result->bad_set[0] != '\0') {
        used = put_text(buffer, room, used, ": ");
        used = put_text(buffer, room, used, result->bad_set);
    }
    return used;
}

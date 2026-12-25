#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "tools/outsidemark/outsidemark.h"

enum { FUZZ_GOOD = 5, FUZZ_WORDS = 8, FUZZ_FIELDS_MAX = 24, FUZZ_GOOD_BELOW = 224, FUZZ_EIGHT_BELOW = 192 };

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
} fuzz_input;

static const char *const fuzz_words[OUTSIDEMARK_FIELD_COUNT][FUZZ_WORDS] = {
    {"outside1", "outside1", "outside1", "outside1", "outside1", "outside2", "outside", "Outside1"},
    {"factory", "papers", "factory", "papers", "factory", "stranger", "abcdefghijklmnopq", "9bad"},
    {"ok", "failed", "open", "ok", "failed", "maybe", "okay", "OK"},
    {"100", "0", "9223372036854", "1766678400", "1", "9223372036855", "01", "-1"},
    {"2000", "0", "9223372036854775807", "1", "1766678400000", "9223372036854775808", "1x", "00"},
    {"50", "0", "9223372036854", "100", "7", "9223372036855", "+5", "99999999999999999999"},
    {"90", "0", "9223372036854", "0", "90", "9223372036855", "1.5", "0x9"},
    {"equal", "none", "differs", "equal", "none", "same", "equals", "None"},
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require_holds(bool holds) {
    if (!holds) abort();
}

static outsidemark_rc check_one(const outsidemark_sets *sets, const char *line, size_t length) {
    outsidemark_result first;
    outsidemark_result second;
    char message[64];
    outsidemark_rc rc_first = outsidemark_read(sets, line, length, &first);
    outsidemark_rc rc_second = outsidemark_read(sets, line, length, &second);
    require_holds(rc_first == rc_second);
    require_holds(memcmp(&first, &second, sizeof first) == 0);
    if (rc_first == OUTSIDEMARK_OK) {
        require_holds(resilience_outside_seen_sound(&first.seen));
        require_holds(outsidemark_sets_has(sets, first.seen.set));
        require_holds(first.seen.taken_us >= 0 && first.seen.oldest_us >= 0 && first.seen.restored_us >= 0);
        require_holds(first.seen.bytes <= INT64_MAX);
        for (size_t index = 0; index < sizeof first.seen.spare_bytes; index++) {
            require_holds(first.seen.spare_bytes[index] == 0);
        }
    }
    if (rc_first == OUTSIDEMARK_UNKNOWN_SET) {
        require_holds(first.bad_set[0] != '\0');
        require_holds(outsidemark_explain(&first, message, sizeof message) > 0);
        require_holds(strstr(message, first.bad_set) != NULL);
    }
    return rc_first;
}

static outsidemark_sets fuzz_sets;
static char fuzz_line[OUTSIDEMARK_MAX_LINE_BYTES + 16];

static uint8_t fuzz_byte(fuzz_input *input) {
    uint8_t byte = 0;
    if (input->size == 0) return 0;
    byte = input->data[0];
    input->data++;
    input->size--;
    return byte;
}

static size_t fuzz_put(size_t used, const char *word) {
    size_t length = strlen(word);
    if (used > 0) fuzz_line[used++] = ' ';
    require_holds(length <= sizeof fuzz_line - used);
    memcpy(fuzz_line + used, word, length);
    return used + length;
}

static size_t fuzz_write_words(fuzz_input *input, bool *all_good) {
    uint8_t count_byte = fuzz_byte(input);
    size_t count = count_byte < FUZZ_EIGHT_BELOW ? OUTSIDEMARK_FIELD_COUNT : count_byte % FUZZ_FIELDS_MAX;
    size_t used = 0;
    *all_good = count == OUTSIDEMARK_FIELD_COUNT;
    for (size_t field = 0; field < count; field++) {
        uint8_t byte = fuzz_byte(input);
        bool good = byte < FUZZ_GOOD_BELOW;
        size_t word = good ? byte % FUZZ_GOOD : FUZZ_GOOD + byte % (FUZZ_WORDS - FUZZ_GOOD);
        used = fuzz_put(used, field < OUTSIDEMARK_FIELD_COUNT ? fuzz_words[field][word] : "0");
        if (!good) *all_good = false;
    }
    return used;
}

static outsidemark_rc check_words(fuzz_input input) {
    bool all_good = false;
    size_t used = fuzz_write_words(&input, &all_good);
    outsidemark_rc code = check_one(&fuzz_sets, fuzz_line, used);
    require_holds((code == OUTSIDEMARK_OK || code == OUTSIDEMARK_UNSOUND) == all_good);
    if (used > 0 && input.size > 1u) {
        size_t place = fuzz_byte(&input) % used;
        memcpy(fuzz_line + place, input.data, 1);
        (void)check_one(&fuzz_sets, fuzz_line, used);
    }
    return code;
}

static void check_raw(const uint8_t *data, size_t size) {
    const char *prefix = "outside1 factory ";
    size_t prefix_len = strlen(prefix);
    size_t copy = size > sizeof fuzz_line ? sizeof fuzz_line : size;
    if (copy > 0) memcpy(fuzz_line, data, copy);
    (void)check_one(&fuzz_sets, fuzz_line, copy);
    if (copy <= sizeof fuzz_line - prefix_len) {
        memcpy(fuzz_line, prefix, prefix_len);
        if (copy > 0) memcpy(fuzz_line + prefix_len, data, copy);
        (void)check_one(&fuzz_sets, fuzz_line, prefix_len + copy);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input none = {NULL, 0};
    fuzz_input input = {data, size};
    outsidemark_sets_init(&fuzz_sets);
    (void)outsidemark_sets_add(&fuzz_sets, "factory");
    (void)outsidemark_sets_add(&fuzz_sets, "papers");
    require_holds(check_words(none) == OUTSIDEMARK_OK);
    (void)check_words(input);
    check_raw(data, size);
    return 0;
}

#include "lib/drv/rootanswer/rootanswer.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"

enum { STATES = 6, FIRST_PRINTED = 32 };

static const char *const state_words[STATES] = {"none", "trying", "serving", "kept", "refused", "waits"};
static const rootanswer_state states[STATES] = {ROOTANSWER_NONE, ROOTANSWER_TRYING, ROOTANSWER_SERVING, ROOTANSWER_KEPT, ROOTANSWER_REFUSED, ROOTANSWER_WAITS};
static const char HEX_DIGITS[] = "0123456789abcdef";
static const char NOTHING[] = "none";

bool rootanswer_has_begun(const rootanswer_place *place) {
    return place->offset > 0 && place->group > 0;
}

static bool take_line(core_str_t *rest, const char *word, core_str_t *value) {
    core_str_t wanted = core_str_from_cstr(word);
    size_t end = wanted.len;
    if (!core_str_starts_with(*rest, wanted)) return false;
    while (end < rest->len && rest->ptr[end] != '\n') end++;
    if (end == rest->len) return false;
    *value = (core_str_t){rest->ptr + wanted.len, end - wanted.len};
    *rest = (core_str_t){rest->ptr + end + 1u, rest->len - end - 1u};
    return true;
}

static bool is_hex(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (memchr(HEX_DIGITS, text.ptr[index], sizeof HEX_DIGITS - 1u) == NULL) return false;
    }
    return text.len == ROOTANSWER_HEX_BYTES;
}

static bool digest_of(core_str_t text, char *digest) {
    if (!is_hex(text)) return false;
    memcpy(digest, text.ptr, text.len);
    return true;
}

static bool digest_or_nothing(core_str_t text, char *digest) {
    return core_str_eq(text, core_str_from_cstr(NOTHING)) || digest_of(text, digest);
}

static bool state_of(core_str_t text, rootanswer *answer) {
    for (uint32_t index = 0; index < STATES; index++) {
        if (!core_str_eq(text, core_str_from_cstr(state_words[index]))) continue;
        answer->state = states[index];
        return true;
    }
    return false;
}

static bool sentence_of(core_str_t text, rootanswer *answer) {
    if (text.len >= sizeof answer->sentence) return false;
    memcpy(answer->sentence, text.ptr, text.len);
    return true;
}

static bool head_read(core_str_t *rest, rootanswer *answer) {
    core_str_t value;
    if (!take_line(rest, "application ", &value) || !core_str_eq(value, core_str_from_cstr("1"))) return false;
    if (!take_line(rest, "running ", &value) || !digest_or_nothing(value, answer->running)) return false;
    return take_line(rest, "served ", &value) && digest_or_nothing(value, answer->served);
}

static bool counts_read(core_str_t *rest, rootanswer *answer) {
    core_str_t value;
    if (!take_line(rest, "number ", &value) || !core_parse_u64(value, &answer->number)) return false;
    if (!take_line(rest, "tries ", &value) || !core_parse_u64(value, &answer->tries)) return false;
    return take_line(rest, "ends ", &value) && core_parse_u64(value, &answer->ends);
}

static bool next_number(core_str_t *rest, uint64_t *number) {
    core_str_t digits;
    return core_str_split_once(*rest, core_str_from_cstr(" "), &digits, rest) && core_parse_u64(digits, number);
}

static bool place_of(core_str_t text, rootanswer_place *place) {
    core_str_t rest = text;
    uint64_t crc = 0;
    if (core_str_eq(text, core_str_from_cstr(NOTHING))) return true;
    if (!next_number(&rest, &place->offset) || !next_number(&rest, &place->group) || !next_number(&rest, &crc)) return false;
    if (crc > UINT32_MAX || !rootanswer_has_begun(place)) return false;
    place->crc = core_at_most_u32(crc, UINT32_MAX);
    return digest_of(rest, place->digest);
}

static bool places_read(core_str_t *rest, rootanswer *answer) {
    core_str_t value;
    if (!take_line(rest, "begun ", &value) || !place_of(value, &answer->begun)) return false;
    return take_line(rest, "place ", &value) && place_of(value, &answer->place);
}

static bool words_read(core_str_t *rest, rootanswer *answer) {
    core_str_t value;
    if (!take_line(rest, "state ", &value) || !state_of(value, answer)) return false;
    if (!take_line(rest, "skipped ", &value) || !core_parse_u64(value, &answer->skipped)) return false;
    return take_line(rest, "said ", &value) && sentence_of(value, answer) && rest->len == 0;
}

static bool is_whole(core_str_t *rest, rootanswer *answer) {
    if (!head_read(rest, answer) || !counts_read(rest, answer)) return false;
    return places_read(rest, answer) && words_read(rest, answer);
}

bool rootanswer_read(core_str_t text, rootanswer *answer) {
    core_str_t rest = text;
    memset(answer, 0, sizeof *answer);
    if (text.ptr != NULL && is_whole(&rest, answer)) return true;
    memset(answer, 0, sizeof *answer);
    return false;
}

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_place(core_buf_t *into, const rootanswer_place *place) {
    if (!rootanswer_has_begun(place)) {
        put(into, NOTHING);
        return;
    }
    core_buf_put_u64(into, place->offset);
    put(into, " ");
    core_buf_put_u64(into, place->group);
    put(into, " ");
    core_buf_put_u64(into, place->crc);
    put(into, " ");
    put(into, place->digest);
}

static void put_digest(core_buf_t *into, const char *digest) {
    put(into, digest[0] == '\0' ? NOTHING : digest);
}

static void put_count(core_buf_t *into, const char *word, uint64_t count) {
    put(into, word);
    core_buf_put_u64(into, count);
}

void rootanswer_write(const rootanswer *answer, core_buf_t *into) {
    put(into, "application 1\nrunning ");
    put_digest(into, answer->running);
    put(into, "\nserved ");
    put_digest(into, answer->served);
    put_count(into, "\nnumber ", answer->number);
    put_count(into, "\ntries ", answer->tries);
    put_count(into, "\nends ", answer->ends);
    put(into, "\nbegun ");
    put_place(into, &answer->begun);
    put(into, "\nplace ");
    put_place(into, &answer->place);
    put(into, "\nstate ");
    put(into, state_words[answer->state]);
    put_count(into, "\nskipped ", answer->skipped);
    put(into, "\nsaid ");
    put(into, answer->sentence);
    put(into, "\n");
}

void rootanswer_say(rootanswer *answer, const char *sentence) {
    size_t length = 0;
    while (length + 1u < sizeof answer->sentence && sentence[length] != '\0') {
        answer->sentence[length] = sentence[length];
        if ((unsigned char)sentence[length] < FIRST_PRINTED) answer->sentence[length] = ' ';
        length++;
    }
    answer->sentence[length] = '\0';
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/publish/publish.h"

enum { PUBLISH_NIBBLE = 4, PUBLISH_LOW_NIBBLE = 15, PUBLISH_DEL = 127, PUBLISH_LOWER = 32, PUBLISH_GH_BYTES = sizeof "gh" - 1 };

const char publish_branch_prefix[] = "agent/";
const char *const publish_programs[PUBLISH_PROGRAMS] = {
    [PUBLISH_STEP_REF] = "git-remote-ref", [PUBLISH_STEP_COPY] = "git-clone", [PUBLISH_STEP_SWITCH] = "git-switch",
    [PUBLISH_STEP_APPLY] = "git-apply", [PUBLISH_STEP_COMMIT] = "git-commit", [PUBLISH_STEP_HEAD] = "git-head",
    [PUBLISH_STEP_PUSH] = "git-push", [PUBLISH_STEP_FIND] = "gh-pull-find", [PUBLISH_STEP_MAKE] = "gh-pull-make",
    [PUBLISH_STEP_DIFF] = "git-diff", [PUBLISH_STEP_FETCH] = "git-fetch", [PUBLISH_STEP_FETCHED] = "git-fetched",
    [PUBLISH_STEP_THERE] = "git-diff", [PUBLISH_STEP_SCAN] = "factory-scan-publish"};

static const char publish_digits[] = "0123456789abcdef";
static const char publish_dash[] = "-";
static const char publish_space[] = " ";
static const char publish_odd[] = "?";
static const char publish_marks[] = "#@[]";
static const char publish_joiner[] = "\xE2\x80\x8D";
static const char publish_untitled[] = "Work on issue ";

size_t publish_name(const publish_card *card, char *text, size_t cap) {
    core_buf_t name;
    if (!core_buf_init(&name, text, cap) || card->hash == NULL) return 0;
    core_buf_put_u64(&name, card->issue);
    core_buf_put(&name, publish_dash, 1u);
    core_buf_put_u64(&name, card->run_id);
    core_buf_put(&name, publish_dash, 1u);
    for (size_t index = 0; index < PUBLISH_NAME_HASH_BYTES; index++) {
        core_buf_put(&name, &publish_digits[card->hash[index] >> PUBLISH_NIBBLE], 1u);
        core_buf_put(&name, &publish_digits[card->hash[index] & PUBLISH_LOW_NIBBLE], 1u);
    }
    return core_buf_overflow(&name) ? 0u : core_buf_len(&name);
}

static size_t left_out(core_str_t rest) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    size_t size = 0;
    if (rest.len == 0u) return 0;
    if (memchr(publish_marks, bytes[0], sizeof publish_marks - 1u) != NULL) return 1;
    size = json_utf8_seq_len(bytes, rest.len);
    return json_utf8_hidden(bytes, size) ? size : 0u;
}

static core_str_t kept_after(core_str_t rest) {
    core_str_t next = {.ptr = rest.ptr + 1, .len = rest.len - 1u};
    size_t gone = left_out(next);
    while (gone > 0u) {
        next = (core_str_t){.ptr = next.ptr + gone, .len = next.len - gone};
        gone = left_out(next);
    }
    return next;
}

static bool link_colon(core_str_t rest) {
    core_str_t first = {.ptr = NULL, .len = 0};
    core_str_t second = {.ptr = NULL, .len = 0};
    if (rest.ptr[0] != ':') return false;
    first = kept_after(rest);
    if (first.len == 0u || first.ptr[0] != '/') return false;
    second = kept_after(first);
    return second.len > 0u && second.ptr[0] == '/';
}

static bool digit(char byte) {
    unsigned char value = (unsigned char)byte;
    return value >= '0' && value <= '9';
}

static bool letter_or_digit(char byte) {
    unsigned char value = (unsigned char)byte;
    unsigned char lower = value | PUBLISH_LOWER;
    return digit(byte) || (lower >= 'a' && lower <= 'z');
}

static bool issue_dash(core_str_t before, core_str_t rest) {
    core_str_t next = {.ptr = NULL, .len = 0};
    if (rest.ptr[0] != '-' || before.len < PUBLISH_GH_BYTES) return false;
    if (((unsigned char)before.ptr[before.len - PUBLISH_GH_BYTES] | PUBLISH_LOWER) != 'g') return false;
    if (((unsigned char)before.ptr[before.len - 1u] | PUBLISH_LOWER) != 'h') return false;
    if (before.len > PUBLISH_GH_BYTES && letter_or_digit(before.ptr[before.len - PUBLISH_GH_BYTES - 1u])) return false;
    next = kept_after(rest);
    return next.len > 0u && digit(next.ptr[0]);
}

static size_t room_for(core_str_t rest, size_t size) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    if (size == 0u) return 1;
    if (size != sizeof publish_joiner - 1u || rest.len == size || memcmp(bytes, publish_joiner, size) != 0) return size;
    return size + json_utf8_seq_len(bytes + size, rest.len - size);
}

static size_t title_put(core_buf_t *title, core_str_t rest) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    size_t size = json_utf8_seq_len(bytes, rest.len);
    if (size == 0u && rest.len < UTF8_MAX_LENGTH && bytes[0] >= UTF8_TWO_BYTE_LEAD) return rest.len;
    if (core_buf_len(title) + room_for(rest, size) > PUBLISH_TITLE_MAX) return rest.len;
    if (size == 0u) {
        core_buf_put(title, publish_odd, 1u);
        return 1;
    }
    if (bytes[0] < ' ' || bytes[0] == PUBLISH_DEL) {
        core_buf_put(title, publish_space, 1u);
        return 1;
    }
    core_buf_put(title, bytes, size);
    return size;
}

static size_t title_step(core_buf_t *title, core_str_t whole, size_t place) {
    core_str_t rest = {.ptr = whole.ptr + place, .len = whole.len - place};
    size_t gone = json_utf8_in_emoji((const unsigned char *)whole.ptr, whole.len, place) ? 0u : left_out(rest);
    if (gone > 0u) return gone;
    if (link_colon(rest) || issue_dash(core_buf_str(title), rest)) return 1;
    return title_put(title, rest);
}

static bool blank(core_str_t text) {
    return core_str_trim(text).len == 0u;
}

size_t publish_title(const publish_card *card, char *text, size_t cap) {
    core_buf_t title;
    size_t used = 0;
    if (!core_buf_init(&title, text, cap)) return 0;
    while (card->title != NULL && used < card->title_len) {
        used += title_step(&title, (core_str_t){.ptr = card->title, .len = card->title_len}, used);
    }
    if (blank(core_buf_str(&title))) {
        core_buf_truncate(&title, 0u);
        core_buf_put_str(&title, core_str_from_cstr(publish_untitled));
        core_buf_put_u64(&title, card->issue);
    }
    return core_buf_overflow(&title) ? 0u : core_buf_len(&title);
}

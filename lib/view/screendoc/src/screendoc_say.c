#include "lib/view/screendoc/src/screendoc_internal.h"

enum { ECHO_BYTES = 64, NEAR_LETTERS = 4, NEAR_MOST = 4, NEAR_BYTES = 40, NEAR_SHARE = 4, FIRST_PRINTABLE = 0x20, LAST_PRINTABLE = 0x7E, LETTER_CASE = 0x20 };

static void say_text(core_buf_t *reasons, const char *text) {
    core_buf_put_str(reasons, core_str_from_cstr(text));
}

static void say_given(core_buf_t *reasons, core_str_t given) {
    size_t shown = given.len < ECHO_BYTES ? given.len : ECHO_BYTES;
    for (size_t index = 0; index < shown; index++) {
        unsigned char byte = (unsigned char)given.ptr[index];
        bool plain = byte >= FIRST_PRINTABLE && byte <= LAST_PRINTABLE;
        if (!plain) {
            core_buf_put_char(reasons, '?');
        } else if (byte == '"') {
            core_buf_put_char(reasons, '\'');
        } else {
            core_buf_put_str(reasons, (core_str_t){.ptr = given.ptr + index, .len = 1});
        }
    }
}

static bool say_open(screendoc_judge *judge, screendoc_where where) {
    core_buf_t *reasons = judge->reasons;
    judge->reason_count++;
    if (judge->reason_count > SCREENDOC_REASONS_MAX) return false;
    say_text(reasons, where.what);
    if (where.name.ptr != NULL) {
        core_buf_put_char(reasons, ' ');
        say_given(reasons, where.name);
    }
    if (where.setting.ptr != NULL) {
        say_text(reasons, ", ");
        say_given(reasons, where.setting);
    }
    say_text(reasons, ": ");
    return true;
}

static uint32_t say_small(char letter) {
    uint32_t byte = (unsigned char)letter;
    return byte >= 'A' && byte <= 'Z' ? byte | LETTER_CASE : byte;
}

static bool say_same(const char *left, const char *right, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (say_small(left[index]) != say_small(right[index])) return false;
    }
    return true;
}

static bool say_holds(core_str_t text, core_str_t other) {
    if (other.len < NEAR_LETTERS) return false;
    for (size_t start = 0; start + other.len <= text.len; start++) {
        if (say_same(text.ptr + start, other.ptr, other.len)) return true;
    }
    return false;
}

static size_t say_least(size_t one, size_t other) {
    return one < other ? one : other;
}

static size_t say_changes(core_str_t left, core_str_t right) {
    size_t row[NEAR_BYTES + 1];
    for (size_t index = 0; index <= right.len; index++) row[index] = index;
    for (size_t line = 0; line < left.len; line++) {
        size_t before = row[0];
        row[0] = line + 1;
        for (size_t index = 0; index < right.len; index++) {
            size_t kept = before + (say_small(left.ptr[line]) == say_small(right.ptr[index]) ? 0 : 1);
            before = row[index + 1];
            row[index + 1] = say_least(kept, 1 + say_least(before, row[index]));
        }
    }
    return row[right.len];
}

static bool say_near(core_str_t name, core_str_t given) {
    if (say_holds(name, given) || say_holds(given, name)) return true;
    if (given.len > NEAR_BYTES) return false;
    return say_changes(name, given) * NEAR_SHARE <= say_least(name.len, given.len);
}

static void say_close(core_buf_t *reasons, const screendoc_reason *reason) {
    uint32_t said = 0;
    for (uint32_t index = 0; index < reason->names.count && said < NEAR_MOST; index++) {
        core_str_t name = reason->names.named(reason->names.list, index);
        if (!say_near(name, reason->given)) continue;
        say_text(reasons, said > 0 ? ", " : " Close to it: ");
        say_given(reasons, name);
        said++;
    }
    if (said > 0) core_buf_put_char(reasons, '.');
}

static void say_names(core_buf_t *reasons, const screendoc_reason *reason) {
    for (uint32_t index = 0; index < reason->names.count; index++) {
        if (index > 0) say_text(reasons, ", ");
        say_given(reasons, reason->names.named(reason->names.list, index));
    }
    say_text(reasons, reason->names.count == 0 ? "nothing." : ".");
}

void screendoc_say(screendoc_judge *judge, screendoc_where where, const char *words) {
    if (!say_open(judge, where)) return;
    say_text(judge->reasons, words);
    core_buf_put_char(judge->reasons, '\n');
}

void screendoc_refuse(screendoc_judge *judge, screendoc_where where, const screendoc_reason *reason) {
    core_buf_t *reasons = judge->reasons;
    if (!say_open(judge, where)) return;
    say_text(reasons, reason->before);
    if (reason->given.ptr != NULL) {
        core_buf_put_char(reasons, '"');
        say_given(reasons, reason->given);
        core_buf_put_char(reasons, '"');
    }
    say_text(reasons, reason->after);
    if (reason->more != NULL) say_text(reasons, reason->more);
    if (reason->names.named != NULL && reason->close) say_close(reasons, reason);
    if (reason->names.named != NULL && !reason->close) say_names(reasons, reason);
    core_buf_put_char(reasons, '\n');
}

void screendoc_refuse_byte(screendoc_judge *judge, screendoc_where where, size_t byte) {
    if (!say_open(judge, where)) return;
    say_text(judge->reasons, "this is not complete JSON; the mistake is at or before byte ");
    core_buf_put_u64(judge->reasons, byte);
    say_text(judge->reasons, ".\n");
}

void screendoc_refuse_range(screendoc_judge *judge, screendoc_where where, uint32_t least, uint32_t most) {
    if (!say_open(judge, where)) return;
    say_text(judge->reasons, "must be a whole number from ");
    core_buf_put_u64(judge->reasons, least);
    say_text(judge->reasons, " to ");
    core_buf_put_u64(judge->reasons, most);
    say_text(judge->reasons, ".\n");
}

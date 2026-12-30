#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/approval_look/approval_look.h"

static size_t look_sign_width(core_str_t text, size_t pos) {
    const size_t width = json_utf8_seq_len((const unsigned char *)text.ptr + pos, text.len - pos);
    return width > 0u ? width : 1u;
}

static size_t look_width_before(core_str_t text, size_t pos) {
    size_t back = 1u;
    while (back < pos && back < UTF8_MAX_LENGTH && json_utf8_continues((unsigned char)text.ptr[pos - back])) back += 1u;
    return back;
}

static bool look_is_blank(core_str_t text, size_t pos) {
    if (pos >= text.len || (unsigned char)text.ptr[pos] <= (unsigned char)' ') return true;
    return json_utf8_blank((const unsigned char *)text.ptr + pos, look_sign_width(text, pos)) != JSON_UTF8_NOT_BLANK;
}

static bool look_is_unseen(core_str_t text, size_t pos) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    if (pos >= text.len) return false;
    return json_utf8_hidden(bytes + pos, look_sign_width(text, pos)) && !json_utf8_in_emoji(bytes, text.len, pos);
}

static size_t look_token_start(core_str_t text, size_t start) {
    size_t pos = start;
    while (pos > 0u && look_is_unseen(text, pos - look_width_before(text, pos))) pos -= look_width_before(text, pos);
    if (pos == start || pos == 0u || look_is_blank(text, pos - look_width_before(text, pos))) return start;
    while (pos > 0u && !look_is_blank(text, pos - look_width_before(text, pos))) pos -= look_width_before(text, pos);
    return pos;
}

static size_t look_token_end(core_str_t text, size_t end) {
    size_t pos = end;
    while (look_is_unseen(text, pos)) pos += look_sign_width(text, pos);
    if (pos == end || look_is_blank(text, pos)) return end;
    while (!look_is_blank(text, pos)) pos += look_sign_width(text, pos);
    return pos;
}

static text_look_hit look_whole_hit(core_str_t text, const text_look_hit *found) {
    text_look_hit hit = *found;
    size_t end = 0u;
    if (hit.offset > text.len || hit.length > text.len - hit.offset) return hit;
    end = look_token_end(text, hit.offset + hit.length);
    hit.offset = look_token_start(text, hit.offset);
    hit.length = end - hit.offset;
    return hit;
}

static char look_small(char sign) {
    static const char capitals[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const char smalls[] = "abcdefghijklmnopqrstuvwxyz";
    const char *found = memchr(capitals, sign, sizeof capitals - 1u);
    if (found == NULL) return sign;
    return smalls[found - capitals];
}

static bool look_is_digit(char sign) {
    static const char digits[] = "0123456789";
    return memchr(digits, sign, sizeof digits - 1u) != NULL;
}

static bool look_same_ascii(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0u; index < left.len; index++) {
        if (look_small(left.ptr[index]) != look_small(right.ptr[index])) return false;
    }
    return true;
}

static core_str_t look_after_scheme(core_str_t address) {
    static const char *const schemes[] = {"https://", "http://"};
    for (size_t index = 0u; index < sizeof schemes / sizeof schemes[0]; index++) {
        const size_t bytes = strlen(schemes[index]);
        if (address.len < bytes) continue;
        if (!look_same_ascii((core_str_t){address.ptr, bytes}, core_str_from_cstr(schemes[index]))) continue;
        return (core_str_t){address.ptr + bytes, address.len - bytes};
    }
    return address;
}

static bool look_ends_host(char sign) {
    return sign == '/' || sign == '?' || sign == '#' || sign == '\\';
}

static core_str_t look_host(core_str_t address) {
    core_str_t host = look_after_scheme(address);
    size_t end = 0u;
    size_t start = 0u;
    while (end < host.len && !look_ends_host(host.ptr[end])) end += 1u;
    for (size_t index = 0u; index < end; index++) {
        if (host.ptr[index] == '@') start = index + 1u;
    }
    host = (core_str_t){host.ptr + start, end - start};
    end = host.len;
    while (end > 0u && look_is_digit(host.ptr[end - 1u])) end -= 1u;
    if (end > 0u && host.ptr[end - 1u] == ':') host.len = end - 1u;
    return host;
}

static bool look_is_own(const approval_look_text *look, const text_look_hit *found) {
    text_look_hit hit;
    core_str_t own;
    if (found->kind != TEXT_LOOK_LINK || look->own_address.len == 0u) return false;
    own = look_host(look->own_address);
    hit = look_whole_hit(look->text, found);
    return own.len > 0u && look_same_ascii(look_host((core_str_t){look->text.ptr + hit.offset, hit.length}), own);
}

static uint32_t look_own_count(const approval_look_text *look) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < look->found->find_count; index++) {
        if (look_is_own(look, &look->found->finds[index])) count += 1u;
    }
    return count;
}

static bool look_is_other(const approval_look_text *look, const text_look_hit *hit) {
    return hit->kind != TEXT_LOOK_DASH && !look_is_own(look, hit);
}

static uint32_t look_other_count(const approval_look_text *look) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < look->found->find_count; index++) {
        if (look_is_other(look, &look->found->finds[index])) count += 1u;
    }
    return count;
}

static const text_look_hit *look_other(const approval_look_text *look, uint32_t wanted) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < look->found->find_count; index++) {
        const text_look_hit *hit = &look->found->finds[index];
        if (!look_is_other(look, hit)) continue;
        if (count == wanted) return hit;
        count += 1u;
    }
    return NULL;
}

uint32_t approval_look_places(const text_look_out *found) {
    return found->counts[TEXT_LOOK_LINK] + found->counts[TEXT_LOOK_CONTACT] + found->counts[TEXT_LOOK_DASH];
}

uint32_t approval_look_lines(const approval_look_text *look) {
    return look_other_count(look) + (look_own_count(look) > 0u ? 1u : 0u) + (look->found->counts[TEXT_LOOK_DASH] > 0u ? 1u : 0u);
}

uint32_t approval_look_line(const approval_look_text *look, uint32_t index, posting_view_buf *buf) {
    const text_look_hit *hit = look_other(look, index);
    const uint32_t own = look_own_count(look);
    if (hit != NULL) {
        const text_look_hit whole = look_whole_hit(look->text, hit);
        text_look_say(&whole, look->text, buf);
        return 1u;
    }
    if (own > 0u && index == look_other_count(look)) {
        posting_view_buf_cstr(buf, "our own link stands in it");
        return own;
    }
    text_look_say_dashes(look->found, look->text, buf);
    return look->found->counts[TEXT_LOOK_DASH];
}

#include <string.h>

#include "systems/posting/editorial/message_number/src/message_number_internal.h"

static const char LINK_HOST[] = "https://t.me/";
static const char LINK_CLOSED[] = "c";
static const char CLOSED_CHAT[] = "-100";

static core_str_t link_part(core_str_t *rest) {
    size_t length = 0;
    core_str_t part;
    while (length < rest->len && rest->ptr[length] != '/') length++;
    part = (core_str_t){rest->ptr, length};
    length += length < rest->len ? 1u : 0u;
    *rest = (core_str_t){rest->ptr + length, rest->len - length};
    return part;
}

static bool same_letter(char left, char right) {
    static const char HIGH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const char LOW[] = "abcdefghijklmnopqrstuvwxyz";
    if (left == right) return true;
    for (size_t index = 0; index < sizeof HIGH - 1u; index++) {
        if ((left == HIGH[index] && right == LOW[index]) || (left == LOW[index] && right == HIGH[index])) return true;
    }
    return false;
}

static bool same_name(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (!same_letter(left.ptr[index], right.ptr[index])) return false;
    }
    return true;
}

static message_link_chat chat_of(bool closed, core_str_t named, core_str_t home) {
    size_t mark = sizeof CLOSED_CHAT - 1u;
    if (home.len == 0) return MESSAGE_LINK_OPEN;
    if (home.ptr[0] == '@') {
        if (closed) return MESSAGE_LINK_OPEN;
        return same_name(named, (core_str_t){home.ptr + 1, home.len - 1u}) ? MESSAGE_LINK_SAME : MESSAGE_LINK_OTHER;
    }
    if (!closed) return MESSAGE_LINK_OPEN;
    if (home.len <= mark || memcmp(home.ptr, CLOSED_CHAT, mark) != 0) return MESSAGE_LINK_OTHER;
    return core_str_eq(named, (core_str_t){home.ptr + mark, home.len - mark}) ? MESSAGE_LINK_SAME : MESSAGE_LINK_OTHER;
}

message_link message_link_read(core_str_t url, core_str_t home) {
    message_link link = {.chat = MESSAGE_LINK_NONE};
    size_t host = sizeof LINK_HOST - 1u;
    core_str_t rest;
    core_str_t named;
    bool closed;
    if (url.ptr == NULL || url.len <= host || memcmp(url.ptr, LINK_HOST, host) != 0) return link;
    rest = (core_str_t){url.ptr + host, url.len - host};
    named = link_part(&rest);
    closed = core_str_eq(named, core_str_from_cstr(LINK_CLOSED));
    if (closed) named = link_part(&rest);
    link.chat = chat_of(closed, named, home);
    link.number = message_number_after(rest, '/');
    if (!message_number_digits(link.number)) link.number = (core_str_t){NULL, 0};
    return link;
}

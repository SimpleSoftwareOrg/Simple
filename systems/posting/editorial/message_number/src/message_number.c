#include "systems/posting/editorial/message_number/message_number.h"

#include <string.h>

#include "systems/posting/editorial/message_number/src/message_number_internal.h"

enum { NUMBER_DIGITS_MAX = 18, POST_DIGITS_MAX = 20 };

static const char DIGITS[] = "0123456789";
static const char SHORT_SIGNS[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";

static bool only_signs(core_str_t text, const char *signs, size_t most) {
    if (text.ptr == NULL || text.len == 0 || text.len > most) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (memchr(signs, text.ptr[index], strlen(signs)) == NULL) return false;
    }
    return true;
}

bool message_number_digits(core_str_t text) {
    return only_signs(text, DIGITS, NUMBER_DIGITS_MAX) && text.ptr[0] != '0';
}

core_str_t message_number_after(core_str_t text, char sign) {
    core_str_t tail = text;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == sign) tail = (core_str_t){text.ptr + index + 1u, text.len - index - 1u};
    }
    return tail;
}

static void join(message_number *dest, core_str_t home, char sign, core_str_t number) {
    size_t used = home.len == 0 ? 0u : home.len + 1u;
    size_t total = used + number.len;
    if (number.len == 0 || total > MESSAGE_NUMBER_MAX) return;
    if (home.len > 0) {
        memcpy(dest->text, home.ptr, home.len);
        dest->text[home.len] = sign;
    }
    memcpy(dest->text + used, number.ptr, number.len);
    memcpy(&dest->len, &total, 1);
}

static message_number_why bot_why(const message_number_given *given, const message_link *link) {
    if (link->chat == MESSAGE_LINK_OTHER || (given->url.len > 0 && link->chat == MESSAGE_LINK_NONE)) return MESSAGE_NUMBER_ELSEWHERE;
    if (given->message.len == 0) return link->number.len > 0 && link->chat == MESSAGE_LINK_OPEN ? MESSAGE_NUMBER_ASK : MESSAGE_NUMBER_OK;
    if (!message_number_digits(given->message)) return MESSAGE_NUMBER_BAD;
    return link->number.len > 0 && !core_str_eq(given->message, link->number) ? MESSAGE_NUMBER_TWO : MESSAGE_NUMBER_OK;
}

static message_number_why read_bot(const message_number_place *place, const message_number_given *given, message_number *dest) {
    message_link link = message_link_read(given->url, place->home);
    message_number_why why = bot_why(given, &link);
    if (why == MESSAGE_NUMBER_OK || why == MESSAGE_NUMBER_ASK) join(dest, place->home, ':', given->message.len > 0 ? given->message : link.number);
    return why;
}

static message_number_why read_feed(const message_number_place *place, const message_number_given *given, message_number *dest) {
    core_str_t post = message_number_after(given->message, '_');
    core_str_t page;
    if (given->message.len == 0) return MESSAGE_NUMBER_OK;
    if (post.len == given->message.len || !only_signs(post, DIGITS, POST_DIGITS_MAX)) return MESSAGE_NUMBER_BAD;
    page = (core_str_t){given->message.ptr, given->message.len - post.len - 1u};
    if (!only_signs(page, DIGITS, POST_DIGITS_MAX)) return MESSAGE_NUMBER_BAD;
    if (place->home.len > 0 && !core_str_eq(page, place->home)) return MESSAGE_NUMBER_ELSEWHERE;
    join(dest, page, '_', post);
    return MESSAGE_NUMBER_OK;
}

static bool take_part(core_str_t *rest, core_str_t wanted) {
    if (!core_str_starts_with(*rest, wanted)) return false;
    *rest = (core_str_t){rest->ptr + wanted.len, rest->len - wanted.len};
    return true;
}

static bool under_home(const message_number_place *place, core_str_t name) {
    core_str_t rest = name;
    return take_part(&rest, core_str_from_cstr("accounts/")) && take_part(&rest, place->home) &&
           take_part(&rest, core_str_from_cstr("/locations/")) && take_part(&rest, place->location) &&
           take_part(&rest, core_str_from_cstr("/localPosts/")) && memchr(rest.ptr, '/', rest.len) == NULL;
}

static message_number_why read_business(const message_number_place *place, const message_number_given *given, message_number *dest) {
    core_str_t short_id = message_number_after(given->message, '/');
    bool whole = short_id.len != given->message.len;
    bool placed = place->home.len > 0 && place->location.len > 0;
    if (given->message.len == 0) return MESSAGE_NUMBER_OK;
    if (!only_signs(short_id, SHORT_SIGNS, given->message.len)) return MESSAGE_NUMBER_BAD;
    if (whole && placed && !under_home(place, given->message)) return MESSAGE_NUMBER_ELSEWHERE;
    join(dest, (core_str_t){NULL, 0}, '/', short_id);
    return whole && !placed ? MESSAGE_NUMBER_ASK : MESSAGE_NUMBER_OK;
}

static message_number_why read_photo(const message_number_given *given, message_number *dest) {
    if (given->message.len == 0) return MESSAGE_NUMBER_OK;
    if (!only_signs(given->message, DIGITS, POST_DIGITS_MAX) || given->message.ptr[0] == '0') return MESSAGE_NUMBER_BAD;
    join(dest, (core_str_t){NULL, 0}, ':', given->message);
    return MESSAGE_NUMBER_OK;
}

static message_number_why read_for(const message_number_place *place, const message_number_given *given, message_number *dest) {
    if (place->service == MESSAGE_NUMBER_BOT) return read_bot(place, given, dest);
    if (place->service == MESSAGE_NUMBER_FEED) return read_feed(place, given, dest);
    if (place->service == MESSAGE_NUMBER_PHOTO) return read_photo(given, dest);
    return place->service == MESSAGE_NUMBER_BUSINESS ? read_business(place, given, dest) : MESSAGE_NUMBER_OK;
}

message_number_why message_number_read(const message_number_place *place, const message_number_given *given, message_number *dest) {
    message_number_why why;
    memset(dest, 0, sizeof *dest);
    why = read_for(place, given, dest);
    if (place->is_unknown != 0) memset(dest, 0, sizeof *dest);
    return why;
}

bool message_number_keep(core_str_t number, message_number *dest) {
    memset(dest, 0, sizeof *dest);
    join(dest, (core_str_t){NULL, 0}, ':', number);
    return dest->len > 0;
}

core_str_t message_number_text(const message_number *number) {
    return (core_str_t){number->text, number->len <= MESSAGE_NUMBER_MAX ? number->len : 0u};
}

core_str_t message_number_shown(core_str_t stored) {
    return message_number_after(message_number_after(stored, ':'), '/');
}

core_str_t message_number_home(core_str_t stored) {
    core_str_t tail = message_number_after(stored, ':');
    return tail.len == stored.len ? (core_str_t){NULL, 0} : (core_str_t){stored.ptr, stored.len - tail.len - 1u};
}

static bool names_its_place(core_str_t stored) {
    return stored.len != message_number_shown(stored).len || memchr(stored.ptr, '_', stored.len) != NULL;
}

static bool has_open_place(core_str_t stored) {
    return stored.len == message_number_shown(stored).len || stored.ptr[0] == '@';
}

bool message_number_same(core_str_t left, core_str_t right, bool one_place) {
    if (left.ptr == NULL || right.ptr == NULL || left.len == 0 || right.len == 0) return false;
    if (core_str_eq(left, right)) return one_place || names_its_place(left);
    if (!one_place || (!has_open_place(left) && !has_open_place(right))) return false;
    return core_str_eq(message_number_shown(left), message_number_shown(right));
}

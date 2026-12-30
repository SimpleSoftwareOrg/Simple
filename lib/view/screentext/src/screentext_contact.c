#include "lib/view/screentext/screentext.h"

enum { DOMAIN_LETTERS = 2, LETTER_CASE = 0x20, OTHER_LETTERS = 0x80 };

static const char *const contact_domains[] = {"com", "net", "org", "bg", "eu", "io", "me", "app", "info", "link", "example", "de", "ru", "uk", "co",
                                              "shop", "xyz", "site", "online", "club", "tv", "ly", "gg", "\201\203"};

static uint32_t contact_small(uint32_t letter) {
    return letter >= 'A' && letter <= 'Z' ? letter | LETTER_CASE : letter;
}

static bool contact_letter(uint32_t letter) {
    return letter >= OTHER_LETTERS || (contact_small(letter) >= 'a' && contact_small(letter) <= 'z');
}

static bool contact_host(uint32_t letter) {
    return contact_letter(letter) || screentext_digit(letter) || letter == '-' || letter == '}';
}

static bool contact_begins(core_str_t text, size_t place, const char *word) {
    size_t index = 0;
    while (word[index] != '\0' && contact_small(screentext_sign_at(text, place + index)) == (unsigned char)word[index]) index++;
    return word[index] == '\0';
}

static bool contact_known_domain(core_str_t text, size_t place, size_t length) {
    for (size_t index = 0; index < sizeof contact_domains / sizeof *contact_domains; index++) {
        if (contact_begins(text, place, contact_domains[index]) && core_str_from_cstr(contact_domains[index]).len == length) return true;
    }
    return false;
}

static bool contact_dot(core_str_t text, size_t dot) {
    size_t length = 0;
    if (dot == 0 || !contact_host(screentext_sign_at(text, dot - 1))) return false;
    while (contact_letter(screentext_sign_at(text, dot + 1 + length))) length++;
    uint32_t next = screentext_sign_at(text, dot + 1 + length);
    if (length >= DOMAIN_LETTERS && next == '/') return true;
    if (screentext_digit(next) || next == '_') return false;
    return contact_known_domain(text, dot + 1, length);
}

static bool contact_mail(core_str_t text, size_t place) {
    return screentext_sign_at(text, place) == '@' && contact_host(screentext_sign_at(text, place - 1)) && contact_host(screentext_sign_at(text, place + 1));
}

bool screentext_has_address(core_str_t folded) {
    for (size_t place = 0; place < folded.len; place++) {
        if (contact_begins(folded, place, "://") || contact_begins(folded, place, "www.") || contact_mail(folded, place)) return true;
        if (screentext_sign_at(folded, place) == '.' && contact_dot(folded, place)) return true;
    }
    return false;
}

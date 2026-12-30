#include <stdbool.h>
#include <string.h>

#include "systems/posting/shared/posting_approval/posting_button.h"

enum { BUTTON_PORT_DIGITS_MAX = sizeof "65535" - 1 };

static bool button_host_char(unsigned char value) {
    bool letter = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z');
    return letter || (value >= '0' && value <= '9') || value == '-' || value == '.';
}

static bool button_port_valid(core_str_t port) {
    if (port.len == 0 || port.len > BUTTON_PORT_DIGITS_MAX) return false;
    for (size_t idx = 0; idx < port.len; idx++) {
        unsigned char value = (unsigned char)port.ptr[idx];
        if (value < '0' || value > '9') return false;
    }
    return true;
}

static bool button_authority_valid(core_str_t authority) {
    size_t host = 0;
    while (host < authority.len && button_host_char((unsigned char)authority.ptr[host])) host++;
    if (host == 0) return false;
    if (host == authority.len) return true;
    if (authority.ptr[host] != ':') return false;
    return button_port_valid((core_str_t){authority.ptr + host + 1u, authority.len - host - 1u});
}

static bool button_path_valid(core_str_t path) {
    for (size_t idx = 0; idx < path.len; idx++) {
        unsigned char value = (unsigned char)path.ptr[idx];
        if (value <= ' ' || value > '~' || value == '?' || value == '#' || value == '\\') return false;
    }
    return path.len > 0 && path.ptr[path.len - 1u] == '/';
}

static bool button_base_valid(core_str_t base) {
    core_str_t scheme = core_str_from_cstr("https://");
    size_t slash = scheme.len;
    if (base.ptr == NULL || base.len > POSTING_BUTTON_BASE_MAX || !core_str_starts_with(base, scheme)) return false;
    while (slash < base.len && base.ptr[slash] != '/') slash++;
    if (!button_authority_valid((core_str_t){base.ptr + scheme.len, slash - scheme.len})) return false;
    return button_path_valid((core_str_t){base.ptr + slash, base.len - slash});
}

static bool button_slug_valid(core_str_t slug) {
    if (slug.ptr == NULL || slug.len > POSTING_BUTTON_SLUG_MAX) return false;
    for (size_t idx = 0; idx < slug.len; idx++) {
        unsigned char value = (unsigned char)slug.ptr[idx];
        if (!((value >= 'a' && value <= 'z') || (value >= '0' && value <= '9') || value == '-')) return false;
    }
    return true;
}

static posting_content_button_status button_refusal(core_str_t base, core_str_t slug) {
    if (!button_base_valid(base)) return POSTING_CONTENT_BUTTON_BAD_BASE;
    if (slug.len == 0) return POSTING_CONTENT_BUTTON_NO_SLUG;
    return button_slug_valid(slug) ? POSTING_CONTENT_BUTTON_ADDRESS : POSTING_CONTENT_BUTTON_BAD_SLUG;
}

void posting_content_button_of(core_str_t base, core_str_t slug, posting_content_button *dest) {
    posting_content_button_status status;
    size_t total;
    if (dest == NULL) return;
    memset(dest, 0, sizeof *dest);
    if (base.len == 0) return;
    status = button_refusal(base, slug);
    dest->status = status & UINT8_MAX;
    if (status != POSTING_CONTENT_BUTTON_ADDRESS) return;
    total = base.len + slug.len + 1u;
    if (total > POSTING_BUTTON_ADDRESS_MAX) return;
    memcpy(dest->address, base.ptr, base.len);
    memcpy(dest->address + base.len, slug.ptr, slug.len);
    dest->address[total - 1u] = '/';
    dest->len = total & UINT8_MAX;
}

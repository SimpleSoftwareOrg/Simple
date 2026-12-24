#include <string.h>

#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

enum {
    PAGETREE_DNS_LABEL_MAX = 63,
    PAGETREE_DNS_HOST_MAX = 253,
    PAGETREE_IPV4_OCTET_MAX = 255,
    PAGETREE_IPV4_OCTETS = 4,
    PAGETREE_LOWER_HEX_OFFSET = 10
};

static const unsigned char pagetree_url_min_byte = 0x21u;
static const unsigned char pagetree_url_max_byte = 0x7Eu;

typedef struct pagetree_url_parts {
    core_str_t host;
    core_str_t path;
} pagetree_url_parts;

bool pagetree_url_bytes_clean(core_str_t url) {
    if (url.len == 0u || url.ptr == NULL) {
        return false;
    }
    for (size_t index = 0u; index < url.len; index++) {
        unsigned char byte = (unsigned char)url.ptr[index];
        if (byte < pagetree_url_min_byte || byte > pagetree_url_max_byte) {
            return false;
        }
        if (byte == (unsigned char)'\\') {
            return false;
        }
    }
    return true;
}

static bool pagetree_is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static bool pagetree_is_lower_label_char(unsigned char byte) {
    return pagetree_is_digit(byte) || (byte >= (unsigned char)'a' && byte <= (unsigned char)'z') ||
           byte == (unsigned char)'-';
}

static int32_t pagetree_hex_val(unsigned char byte) {
    if (pagetree_is_digit(byte)) {
        return (int32_t)(byte - (unsigned char)'0');
    }
    if (byte >= (unsigned char)'a' && byte <= (unsigned char)'f') {
        return (int32_t)(byte - (unsigned char)'a') + PAGETREE_LOWER_HEX_OFFSET;
    }
    if (byte >= (unsigned char)'A' && byte <= (unsigned char)'F') {
        return (int32_t)(byte - (unsigned char)'A') + PAGETREE_LOWER_HEX_OFFSET;
    }
    return -1;
}

static bool pagetree_scan_label_chars(core_str_t label, bool *all_digits_out, uint32_t *value_out) {
    bool all_digits = true;
    uint32_t value = 0u;
    for (size_t index = 0u; index < label.len; index++) {
        unsigned char byte = (unsigned char)label.ptr[index];
        if (!pagetree_is_lower_label_char(byte)) {
            return false;
        }
        if (!pagetree_is_digit(byte)) {
            all_digits = false;
        } else if (value <= (uint32_t)PAGETREE_IPV4_OCTET_MAX) {
            value = value * 10u + (uint32_t)(byte - (unsigned char)'0');
        }
    }
    *all_digits_out = all_digits;
    *value_out = value;
    return true;
}

static bool pagetree_label_valid(core_str_t label, bool *all_digits_out, bool *octet_ok_out) {
    if (label.len == 0u || label.len > (size_t)PAGETREE_DNS_LABEL_MAX) {
        return false;
    }
    if (label.ptr[0] == '-' || label.ptr[label.len - 1u] == '-') {
        return false;
    }
    bool all_digits = false;
    uint32_t value = 0u;
    if (!pagetree_scan_label_chars(label, &all_digits, &value)) {
        return false;
    }
    *all_digits_out = all_digits;
    *octet_ok_out = all_digits && !(label.len > 1u && label.ptr[0] == '0') && value <= (uint32_t)PAGETREE_IPV4_OCTET_MAX;
    return true;
}

static bool pagetree_hex_numeric_label(core_str_t label) {
    if (label.len < 3u || label.ptr[0] != '0' || label.ptr[1] != 'x') {
        return false;
    }
    for (size_t index = 2u; index < label.len; index++) {
        if (pagetree_hex_val((unsigned char)label.ptr[index]) < 0) {
            return false;
        }
    }
    return true;
}

static core_str_t pagetree_take_label(core_str_t *rest, bool *done_out) {
    const char *dot = memchr(rest->ptr, '.', rest->len);
    if (dot == NULL) {
        *done_out = true;
        return *rest;
    }
    size_t len = (size_t)(dot - rest->ptr);
    core_str_t label = {rest->ptr, len};
    *rest = (core_str_t){dot + 1, rest->len - len - 1u};
    *done_out = false;
    return label;
}

static bool pagetree_walk_host_labels(core_str_t host, uint32_t *count_out, bool *octets_out, bool *numeric_last_out) {
    core_str_t rest = host;
    bool done = false;
    bool last_digits = false;
    bool last_hex = false;
    *count_out = 0u;
    *octets_out = true;
    while (!done) {
        core_str_t label = pagetree_take_label(&rest, &done);
        bool octet_ok = false;
        if (!pagetree_label_valid(label, &last_digits, &octet_ok)) {
            return false;
        }
        last_hex = pagetree_hex_numeric_label(label);
        *count_out = *count_out + 1u;
        *octets_out = *octets_out && octet_ok;
    }
    *numeric_last_out = last_digits || last_hex;
    return true;
}

bool pagetree_host_valid(core_str_t host) {
    if (host.len == 0u || host.len > (size_t)PAGETREE_DNS_HOST_MAX || host.ptr == NULL) {
        return false;
    }
    uint32_t count = 0u;
    bool all_octets = false;
    bool numeric_last = false;
    if (!pagetree_walk_host_labels(host, &count, &all_octets, &numeric_last)) {
        return false;
    }
    return !numeric_last || (count == (uint32_t)PAGETREE_IPV4_OCTETS && all_octets);
}

static bool pagetree_bad_pct_value(uint32_t decoded) {
    return decoded == 0x2Eu || decoded == 0x2Fu || decoded == 0x5Cu || decoded == 0x00u;
}

static bool pagetree_pct_ok(core_str_t segment, size_t index) {
    if (index + 2u >= segment.len) {
        return false;
    }
    int32_t high = pagetree_hex_val((unsigned char)segment.ptr[index + 1u]);
    int32_t low = pagetree_hex_val((unsigned char)segment.ptr[index + 2u]);
    if (high < 0 || low < 0) {
        return false;
    }
    uint32_t decoded = ((uint32_t)high << 4u) | (uint32_t)low;
    return !pagetree_bad_pct_value(decoded);
}

static bool pagetree_path_segment_valid(core_str_t segment) {
    if (core_str_eq(segment, core_str_from_cstr(".")) || core_str_eq(segment, core_str_from_cstr(".."))) {
        return false;
    }
    for (size_t index = 0u; index < segment.len; index++) {
        if (segment.ptr[index] != '%') {
            continue;
        }
        if (!pagetree_pct_ok(segment, index)) {
            return false;
        }
        index += 2u;
    }
    return true;
}

static bool pagetree_path_valid(core_str_t path) {
    if (path.len == 0u) {
        return true;
    }
    size_t start = 1u;
    for (size_t index = 1u; index <= path.len; index++) {
        if (index == path.len || path.ptr[index] == '/') {
            core_str_t segment = {path.ptr + start, index - start};
            if (!pagetree_path_segment_valid(segment)) {
                return false;
            }
            start = index + 1u;
        }
    }
    return true;
}

static core_str_t pagetree_cut_query(core_str_t path) {
    for (size_t index = 0u; index < path.len; index++) {
        if (path.ptr[index] == '?' || path.ptr[index] == '#') {
            return (core_str_t){path.ptr, index};
        }
    }
    return path;
}

static bool pagetree_strip_scheme(core_str_t url, bool *is_https_out, core_str_t *rest_out) {
    core_str_t https_prefix = core_str_from_cstr("https://");
    core_str_t http_prefix = core_str_from_cstr("http://");
    if (core_str_starts_with(url, https_prefix)) {
        *is_https_out = true;
        *rest_out = (core_str_t){url.ptr + https_prefix.len, url.len - https_prefix.len};
        return true;
    }
    if (core_str_starts_with(url, http_prefix)) {
        *is_https_out = false;
        *rest_out = (core_str_t){url.ptr + http_prefix.len, url.len - http_prefix.len};
        return true;
    }
    return false;
}

static bool pagetree_parse_url(core_str_t url, pagetree_url_parts *out) {
    if (!pagetree_url_bytes_clean(url)) {
        return false;
    }
    core_str_t rest = {NULL, 0u};
    bool is_https = false;
    if (!pagetree_strip_scheme(url, &is_https, &rest)) {
        return false;
    }
    const char *slash = memchr(rest.ptr, '/', rest.len);
    core_str_t host = slash == NULL ? rest : (core_str_t){rest.ptr, (size_t)(slash - rest.ptr)};
    core_str_t path = slash == NULL ? (core_str_t){NULL, 0u} : pagetree_cut_query((core_str_t){slash, rest.len - host.len});
    if (!pagetree_host_valid(host) || !(is_https || deskaddress_is_test_host(host)) || !pagetree_path_valid(path)) {
        return false;
    }
    *out = (pagetree_url_parts){host, path};
    return true;
}

bool pagetree_link_valid(core_str_t address) {
    core_str_t rest = {NULL, 0u};
    bool is_https = false;
    if (!pagetree_url_bytes_clean(address) || !pagetree_strip_scheme(address, &is_https, &rest)) {
        return false;
    }
    const char *slash = memchr(rest.ptr, '/', rest.len);
    core_str_t host = slash == NULL ? rest : (core_str_t){rest.ptr, (size_t)(slash - rest.ptr)};
    if (!pagetree_host_valid(host) || rest.len - host.len > (size_t)PAGETREE_LINK_PATH_MAX) {
        return false;
    }
    return memchr(rest.ptr, '?', rest.len) == NULL && memchr(rest.ptr, '#', rest.len) == NULL;
}

static bool pagetree_host_listed(const pagetree_host_list *hosts, core_str_t host) {
    if (hosts == NULL || hosts->count > (size_t)PAGETREE_FRAME_HOSTS_MAX) {
        return false;
    }
    for (size_t index = 0u; index < hosts->count; index++) {
        if (core_str_eq(hosts->hosts[index], host)) {
            return true;
        }
    }
    return false;
}

static bool pagetree_prefix_usable(core_str_t prefix) {
    return pagetree_url_bytes_clean(prefix) && prefix.ptr[0] == '/' && memchr(prefix.ptr, '?', prefix.len) == NULL &&
           memchr(prefix.ptr, '#', prefix.len) == NULL;
}

pagetree_link_status pagetree_link_leads(const pagetree_doc *doc, uint32_t index, const pagetree_host_list *hosts,
                                         core_str_t path) {
    pagetree_url_parts parts;
    if (!pagetree_doc_usable(doc) || index >= doc->item_count || !doc->items[index].has_to) {
        return PAGETREE_LINK_NO_ADDRESS;
    }
    const pagetree_item *item = &doc->items[index];
    if (!pagetree_parse_url((core_str_t){doc->text_pool + item->to_offset, item->to_len}, &parts)) {
        return PAGETREE_LINK_NO_ADDRESS;
    }
    if (!pagetree_host_listed(hosts, parts.host)) {
        return PAGETREE_LINK_OTHER_HOST;
    }
    if (!pagetree_prefix_usable(path) || !deskaddress_path_matches(parts.path, path)) {
        return PAGETREE_LINK_OTHER_PATH;
    }
    return PAGETREE_LINK_YES;
}

bool pagetree_link_is(const pagetree_doc *doc, uint32_t index, core_str_t host, core_str_t path) {
    pagetree_host_list hosts = {.count = 1u, .hosts = {host}};
    pagetree_url_parts parts;
    if (pagetree_link_leads(doc, index, &hosts, path) != PAGETREE_LINK_YES) {
        return false;
    }
    const pagetree_item *item = &doc->items[index];
    return pagetree_parse_url((core_str_t){doc->text_pool + item->to_offset, item->to_len}, &parts) &&
           core_str_eq(parts.path, path);
}

bool pagetree_is_start_page(const pagetree_doc *doc) {
    return pagetree_doc_usable(doc) &&
           core_str_eq((core_str_t){doc->url, doc->url_len}, core_str_from_cstr("file:///config/start.html"));
}

bool pagetree_url_host_is(core_str_t url, core_str_t host) {
    pagetree_url_parts parts;
    if (!pagetree_host_valid(host)) {
        return false;
    }
    if (!pagetree_parse_url(url, &parts)) {
        return false;
    }
    return core_str_eq(parts.host, host);
}

bool pagetree_url_path_starts(core_str_t url, core_str_t prefix) {
    pagetree_url_parts parts;
    if (!pagetree_prefix_usable(prefix)) {
        return false;
    }
    if (!pagetree_parse_url(url, &parts)) {
        return false;
    }
    return deskaddress_path_matches(parts.path, prefix);
}

bool pagetree_host_is(const pagetree_doc *doc, core_str_t host) {
    if (!pagetree_doc_usable(doc)) {
        return false;
    }
    return pagetree_url_host_is((core_str_t){doc->url, doc->url_len}, host);
}

bool pagetree_path_starts(const pagetree_doc *doc, core_str_t prefix) {
    if (!pagetree_doc_usable(doc)) {
        return false;
    }
    return pagetree_url_path_starts((core_str_t){doc->url, doc->url_len}, prefix);
}

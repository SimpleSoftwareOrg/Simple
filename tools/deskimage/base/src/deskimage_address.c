#include <string.h>

#include "tools/deskimage/base/deskimage_base.h"

typedef struct deskimage_ipv6_side {
    uint16_t groups[8];
    uint32_t count;
} deskimage_ipv6_side;

static void deskimage_address_fail_invalid(deskimage_error *error, const char *role, core_str_t candidate) {
    core_buf_t buf;
    deskimage_error_start_bare(error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr("invalid "));
    core_buf_put_str(&buf, core_str_from_cstr(role));
    core_buf_put_str(&buf, core_str_from_cstr(" address: "));
    deskimage_put_repr(&buf, candidate);
}

static void deskimage_address_fail_unicast(deskimage_error *error, const char *role, core_str_t candidate) {
    core_buf_t buf;
    deskimage_error_start_bare(error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr(role));
    core_buf_put_str(&buf, core_str_from_cstr(" address must be unicast: "));
    deskimage_put_repr(&buf, candidate);
}

static void deskimage_address_fail_empty(deskimage_error *error, const char *role) {
    core_buf_t buf;
    deskimage_error_start_bare(error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr("empty "));
    core_buf_put_str(&buf, core_str_from_cstr(role));
    core_buf_put_str(&buf, core_str_from_cstr(" address"));
}

static bool deskimage_address_chars_ok(core_str_t candidate) {
    for (size_t index = 0; index < candidate.len; index++) {
        unsigned char byte = (unsigned char)candidate.ptr[index];
        bool digit = byte >= '0' && byte <= '9';
        bool hex_upper = byte >= 'A' && byte <= 'F';
        bool hex_lower = byte >= 'a' && byte <= 'f';
        if (!digit && !hex_upper && !hex_lower && byte != ':' && byte != '.') {
            return false;
        }
    }
    return true;
}

static bool deskimage_next_part(core_str_t text, size_t *cursor, char separator, core_str_t *part) {
    if (*cursor > text.len) {
        return false;
    }
    size_t start = *cursor;
    size_t position = start;
    while (position < text.len && text.ptr[position] != separator) {
        position++;
    }
    *part = (core_str_t){text.ptr + start, position - start};
    *cursor = position < text.len ? position + 1u : text.len + 1u;
    return true;
}

static bool deskimage_octet_value(core_str_t part, uint32_t *out) {
    uint32_t value = 0;
    for (size_t index = 0; index < part.len; index++) {
        unsigned char byte = (unsigned char)part.ptr[index];
        if (byte < '0' || byte > '9') {
            return false;
        }
        value = value * 10u + (uint32_t)(byte - '0');
    }
    *out = value;
    return true;
}

static bool deskimage_parse_octet(core_str_t part, uint8_t *out) {
    uint32_t value = 0;
    if (part.len == 0u || part.len > 3u || part.ptr == NULL) {
        return false;
    }
    if (part.len > 1u && part.ptr[0] == '0') {
        return false;
    }
    if (!deskimage_octet_value(part, &value) || value > 255u) {
        return false;
    }
    *out = (uint8_t)value;
    return true;
}

static bool deskimage_parse_ipv4_bytes(core_str_t token, uint8_t bytes[4]) {
    size_t cursor = 0;
    for (uint32_t index = 0; index < 4u; index++) {
        core_str_t part;
        if (!deskimage_next_part(token, &cursor, '.', &part) || !deskimage_parse_octet(part, &bytes[index])) {
            return false;
        }
    }
    return cursor == token.len + 1u;
}

static bool deskimage_parse_ipv4(core_str_t candidate, deskimage_address *out) {
    uint8_t bytes[4];
    if (!deskimage_parse_ipv4_bytes(candidate, bytes)) {
        return false;
    }
    memset(out, 0, sizeof *out);
    memcpy(out->bytes, bytes, 4u);
    out->version = 4u;
    return true;
}

static bool deskimage_hex_nibble(unsigned char byte, uint32_t *out) {
    if (byte >= '0' && byte <= '9') {
        *out = (uint32_t)(byte - '0');
        return true;
    }
    if (byte >= 'a' && byte <= 'f') {
        *out = (uint32_t)(byte - 'a') + 10u;
        return true;
    }
    if (byte >= 'A' && byte <= 'F') {
        *out = (uint32_t)(byte - 'A') + 10u;
        return true;
    }
    return false;
}

static bool deskimage_parse_hex_group(core_str_t piece, uint16_t *out) {
    uint32_t value = 0;
    if (piece.len == 0u || piece.len > 4u || piece.ptr == NULL) {
        return false;
    }
    for (size_t index = 0; index < piece.len; index++) {
        uint32_t nibble = 0;
        if (!deskimage_hex_nibble((unsigned char)piece.ptr[index], &nibble)) {
            return false;
        }
        value = (value << 4) | nibble;
    }
    *out = (uint16_t)value;
    return true;
}

static bool deskimage_piece_has_dot(core_str_t piece) {
    for (size_t index = 0; index < piece.len; index++) {
        if (piece.ptr[index] == '.') {
            return true;
        }
    }
    return false;
}

static bool deskimage_ipv6_append_v4(deskimage_ipv6_side *side, core_str_t piece) {
    uint8_t bytes[4];
    if (!deskimage_parse_ipv4_bytes(piece, bytes) || side->count + 2u > 8u) {
        return false;
    }
    side->groups[side->count] = (uint16_t)(((uint32_t)bytes[0] << 8) | (uint32_t)bytes[1]);
    side->groups[side->count + 1u] = (uint16_t)(((uint32_t)bytes[2] << 8) | (uint32_t)bytes[3]);
    side->count += 2u;
    return true;
}

static bool deskimage_ipv6_add_piece(deskimage_ipv6_side *side, core_str_t piece, bool allow_ipv4,
                                     bool is_last) {
    if (piece.len == 0u) {
        return false;
    }
    if (deskimage_piece_has_dot(piece)) {
        if (!allow_ipv4 || !is_last) {
            return false;
        }
        return deskimage_ipv6_append_v4(side, piece);
    }
    if (side->count >= 8u || !deskimage_parse_hex_group(piece, &side->groups[side->count])) {
        return false;
    }
    side->count++;
    return true;
}

static bool deskimage_ipv6_parse_side(core_str_t side, deskimage_ipv6_side *out, bool allow_ipv4) {
    out->count = 0;
    if (side.len == 0u) {
        return true;
    }
    size_t start = 0;
    for (size_t position = 0; position <= side.len; position++) {
        bool end = position == side.len || side.ptr[position] == ':';
        if (!end) {
            continue;
        }
        core_str_t piece = {side.ptr + start, position - start};
        if (!deskimage_ipv6_add_piece(out, piece, allow_ipv4, position == side.len)) {
            return false;
        }
        start = position + 1u;
    }
    return true;
}

static void deskimage_ipv6_store_bytes(const uint16_t groups[8], uint8_t bytes[16]) {
    for (uint32_t index = 0; index < 8u; index++) {
        bytes[index * 2u] = (uint8_t)((groups[index] >> 8) & 0xffu);
        bytes[index * 2u + 1u] = (uint8_t)(groups[index] & 0xffu);
    }
}

static bool deskimage_find_double_colon(core_str_t candidate, uint32_t *position) {
    for (size_t index = 0; index + 1u < candidate.len; index++) {
        if (candidate.ptr[index] == ':' && candidate.ptr[index + 1u] == ':') {
            *position = (uint32_t)index;
            return true;
        }
    }
    return false;
}

static bool deskimage_ipv6_fill_double(core_str_t candidate, uint32_t double_pos, uint16_t groups[8]) {
    deskimage_ipv6_side left;
    deskimage_ipv6_side right;
    core_str_t left_text = {candidate.ptr, double_pos};
    core_str_t right_text = {candidate.ptr + double_pos + 2u, candidate.len - double_pos - 2u};
    if (!deskimage_ipv6_parse_side(left_text, &left, false) ||
        !deskimage_ipv6_parse_side(right_text, &right, true) || left.count + right.count >= 8u) {
        return false;
    }
    for (uint32_t index = 0; index < left.count; index++) {
        groups[index] = left.groups[index];
    }
    for (uint32_t index = 0; index < right.count; index++) {
        groups[8u - right.count + index] = right.groups[index];
    }
    return true;
}

static bool deskimage_parse_ipv6(core_str_t candidate, deskimage_address *out) {
    uint16_t groups[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint32_t double_pos = 0;
    bool has_double = deskimage_find_double_colon(candidate, &double_pos);
    if (has_double) {
        if (!deskimage_ipv6_fill_double(candidate, double_pos, groups)) {
            return false;
        }
    } else {
        deskimage_ipv6_side whole;
        if (!deskimage_ipv6_parse_side(candidate, &whole, true) || whole.count != 8u) {
            return false;
        }
        memcpy(groups, whole.groups, sizeof groups);
    }
    memset(out, 0, sizeof *out);
    out->version = 6u;
    deskimage_ipv6_store_bytes(groups, out->bytes);
    return true;
}

static void deskimage_put_hex16(core_buf_t *buf, uint16_t value) {
    static const char digits[] = "0123456789abcdef";
    char temp[4];
    uint32_t position = 4u;
    do {
        position--;
        temp[position] = digits[value & 0x0fu];
        value = (uint16_t)(value >> 4u);
    } while (value != 0u);
    core_buf_put(buf, temp + position, 4u - position);
}

static uint32_t deskimage_ipv6_run_at(const uint16_t groups[8], uint32_t index) {
    uint32_t length = 0;
    while (index + length < 8u && groups[index + length] == 0u) {
        length++;
    }
    return length;
}

static void deskimage_ipv6_best_run(const uint16_t groups[8], uint32_t *best_start, uint32_t *best_length) {
    uint32_t index = 0;
    *best_start = 0;
    *best_length = 0;
    while (index < 8u) {
        uint32_t length = deskimage_ipv6_run_at(groups, index);
        if (length > *best_length) {
            *best_start = index;
            *best_length = length;
        }
        index += length > 0u ? length : 1u;
    }
    if (*best_length < 2u) {
        *best_length = 0;
    }
}

static void deskimage_ipv6_emit_groups(core_buf_t *buf, const uint16_t groups[8], uint32_t best_start,
                                       uint32_t best_length) {
    bool need_colon = false;
    for (uint32_t index = 0; index < 8u; index++) {
        if (best_length >= 2u && index == best_start) {
            core_buf_put_str(buf, core_str_from_cstr("::"));
            index += best_length - 1u;
            need_colon = false;
            continue;
        }
        if (need_colon) {
            core_buf_put_char(buf, ':');
        }
        deskimage_put_hex16(buf, groups[index]);
        need_colon = true;
    }
}

static void deskimage_ipv6_format(const uint16_t groups[8], char *text, uint32_t *length) {
    uint32_t best_start = 0;
    uint32_t best_length = 0;
    deskimage_ipv6_best_run(groups, &best_start, &best_length);
    core_buf_t buf;
    (void)core_buf_init(&buf, text, 46u);
    deskimage_ipv6_emit_groups(&buf, groups, best_start, best_length);
    *length = (uint32_t)core_buf_len(&buf);
}

static void deskimage_format_ipv4(const uint8_t bytes[4], char *text, uint32_t *length) {
    core_buf_t buf;
    (void)core_buf_init(&buf, text, 46u);
    for (uint32_t index = 0; index < 4u; index++) {
        if (index > 0u) {
            core_buf_put_char(&buf, '.');
        }
        core_buf_put_u64(&buf, bytes[index]);
    }
    *length = (uint32_t)core_buf_len(&buf);
}

static void deskimage_classify_v4(deskimage_address *address) {
    address->unspecified = (address->bytes[0] == 0u && address->bytes[1] == 0u &&
                            address->bytes[2] == 0u && address->bytes[3] == 0u) ? 1u : 0u;
    address->loopback = address->bytes[0] == 127u ? 1u : 0u;
    address->multicast = (address->bytes[0] >= 224u && address->bytes[0] <= 239u) ? 1u : 0u;
}

static void deskimage_classify_v6(deskimage_address *address) {
    bool all_zero = true;
    for (uint32_t index = 0; index < 16u; index++) {
        if (address->bytes[index] != 0u) {
            all_zero = false;
        }
    }
    bool loop = true;
    for (uint32_t index = 0; index < 15u; index++) {
        if (address->bytes[index] != 0u) {
            loop = false;
        }
    }
    address->unspecified = all_zero ? 1u : 0u;
    address->loopback = loop && address->bytes[15] == 1u ? 1u : 0u;
    address->multicast = address->bytes[0] == 0xffu ? 1u : 0u;
}

static void deskimage_address_classify(deskimage_address *address) {
    if (address->version == 4u) {
        deskimage_classify_v4(address);
        return;
    }
    deskimage_classify_v6(address);
}

static bool deskimage_address_broadcast(const deskimage_address *address) {
    return address->version == 4u && address->bytes[0] == 255u && address->bytes[1] == 255u &&
           address->bytes[2] == 255u && address->bytes[3] == 255u;
}

static void deskimage_format_address(deskimage_address *address) {
    if (address->version == 4u) {
        deskimage_format_ipv4(address->bytes, address->text, &address->text_len);
        return;
    }
    uint16_t groups[8];
    for (uint32_t index = 0; index < 8u; index++) {
        groups[index] = (uint16_t)(((uint32_t)address->bytes[index * 2u] << 8) |
                                   (uint32_t)address->bytes[index * 2u + 1u]);
    }
    deskimage_ipv6_format(groups, address->text, &address->text_len);
}

static bool deskimage_interface_chars_valid(core_str_t candidate) {
    if (!(candidate.ptr[0] >= 'a' && candidate.ptr[0] <= 'z')) {
        return false;
    }
    for (size_t index = 1; index < candidate.len; index++) {
        unsigned char byte = (unsigned char)candidate.ptr[index];
        bool allowed = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
                       byte == '_' || byte == '-';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

bool deskimage_interface_check(deskimage_error *error, core_str_t candidate) {
    core_buf_t buf;
    if (error == NULL) {
        return false;
    }
    deskimage_error_clear(error);
    if (candidate.len == 0u || candidate.ptr == NULL) {
        return deskimage_error_bare_text(error, "empty interface name");
    }
    if (candidate.len <= DESKIMAGE_DEFAULT_INTERFACE_BYTES && deskimage_interface_chars_valid(candidate)) {
        return true;
    }
    deskimage_error_start_bare(error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr("invalid interface name: "));
    deskimage_put_repr(&buf, candidate);
    return false;
}

static bool deskimage_try_parse_address(core_str_t candidate, deskimage_address *out) {
    if (!deskimage_address_chars_ok(candidate)) {
        return false;
    }
    if (deskimage_parse_ipv4(candidate, out)) {
        return true;
    }
    return deskimage_parse_ipv6(candidate, out);
}

static bool deskimage_address_unicast_ok(const deskimage_address *address) {
    return address->unspecified == 0u && address->multicast == 0u &&
           !deskimage_address_broadcast(address);
}

static bool deskimage_finish_address(deskimage_error *error, const char *role, core_str_t candidate,
                                     deskimage_address *out) {
    deskimage_address_classify(out);
    deskimage_format_address(out);
    if (!deskimage_address_unicast_ok(out)) {
        deskimage_address_fail_unicast(error, role, candidate);
        return false;
    }
    return true;
}

bool deskimage_address_parse(deskimage_error *error, const char *role, core_str_t candidate,
                             deskimage_address *out) {
    if (error == NULL || role == NULL || out == NULL) {
        return false;
    }
    deskimage_error_clear(error);
    if (candidate.len == 0u || candidate.ptr == NULL) {
        deskimage_address_fail_empty(error, role);
        return false;
    }
    if (!deskimage_try_parse_address(candidate, out)) {
        deskimage_address_fail_invalid(error, role, candidate);
        return false;
    }
    return deskimage_finish_address(error, role, candidate, out);
}

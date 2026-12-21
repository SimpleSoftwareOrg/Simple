#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

uint32_t desk_ctl_u32_from_size(size_t value) {
    uint32_t out = 0u;
    size_t capped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &capped, sizeof out);
    return out;
}

uint16_t desk_ctl_u16_from_u32(uint32_t value) {
    uint16_t out = 0u;
    uint32_t capped = value > UINT16_MAX ? UINT16_MAX : value;
    memcpy(&out, &capped, sizeof out);
    return out;
}

uint8_t desk_ctl_u8_from_u32(uint32_t value) {
    uint8_t out = 0u;
    uint32_t capped = value > UINT8_MAX ? UINT8_MAX : value;
    memcpy(&out, &capped, sizeof out);
    return out;
}

void desk_ctl_copy_reason(char dst[DESK_CTL_REASON_MAX], const char *src) {
    size_t len = src == NULL ? 0u : strlen(src);
    if (len >= DESK_CTL_REASON_MAX) len = DESK_CTL_REASON_MAX - 1u;
    memset(dst, 0, DESK_CTL_REASON_MAX);
    if (len > 0u) memcpy(dst, src, len);
}

void desk_ctl_set_err(desk_ctl_parse_err *err, uint32_t line, const char *reason) {
    if (err == NULL) return;
    err->line = line;
    memset(err->key, 0, sizeof err->key);
    desk_ctl_copy_reason(err->reason, reason);
}

void desk_cfg_set_key_err(desk_ctl_parse_err *err, uint32_t line, desk_ctl_span key, const char *reason) {
    size_t length;
    if (err == NULL) return;
    err->line = line;
    desk_ctl_copy_reason(err->reason, reason);
    length = key.len < DESK_CTL_GUEST_KEY_MAX ? key.len : DESK_CTL_GUEST_KEY_MAX;
    memset(err->key, 0, sizeof err->key);
    if (key.ptr != NULL && length > 0u) memcpy(err->key, key.ptr, length);
}

static bool desk_ctl_lower_or_digit_ok(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_';
}

bool desk_ctl_site_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len < DESK_CTL_SITE_NAME_MIN || name.len > DESK_CTL_SITE_NAME_MAX) {
        return false;
    }
    if ((unsigned char)name.ptr[0] < 'a' || (unsigned char)name.ptr[0] > 'z') return false;
    for (size_t idx = 1u; idx < name.len; idx++) {
        if (!desk_ctl_lower_or_digit_ok((unsigned char)name.ptr[idx])) return false;
    }
    return true;
}

bool desk_ctl_kfs_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > PORTS_KFS_NAME_MAX) return false;
    if (name.ptr[0] == '.') return false;
    for (size_t idx = 0u; idx < name.len; idx++) {
        unsigned char byte = (unsigned char)name.ptr[idx];
        if (byte == '/' || byte < 0x20u || byte == 0x7fu) return false;
    }
    return true;
}

bool desk_ctl_parse_u64_span(desk_ctl_span span, uint64_t *out_val) {
    uint64_t accum = 0u;
    if (span.ptr == NULL || span.len == 0u || span.len > 20u || out_val == NULL) return false;
    for (size_t idx = 0u; idx < span.len; idx++) {
        unsigned char byte = (unsigned char)span.ptr[idx];
        uint64_t digit;
        if (byte < '0' || byte > '9') return false;
        digit = (uint64_t)(byte - '0');
        if (accum > (UINT64_MAX - digit) / 10u) return false;
        accum = accum * 10u + digit;
    }
    *out_val = accum;
    return true;
}

bool desk_ctl_parse_u32_span(desk_ctl_span span, uint32_t *out_val) {
    uint64_t wide = 0u;
    uint32_t narrow = 0u;
    if (out_val == NULL || !desk_ctl_parse_u64_span(span, &wide) || wide > UINT32_MAX) return false;
    memcpy(&narrow, &wide, sizeof narrow);
    *out_val = narrow;
    return true;
}

bool desk_ctl_parse_i64_span(desk_ctl_span span, int64_t *out_val) {
    uint64_t mag = 0u;
    if (span.ptr == NULL || span.len == 0u || out_val == NULL) return false;
    if (span.ptr[0] == '-') {
        desk_ctl_span tail = {span.ptr + 1u, span.len - 1u};
        if (!desk_ctl_parse_u64_span(tail, &mag) || mag > (uint64_t)INT64_MAX + 1u) return false;
        *out_val = mag == (uint64_t)INT64_MAX + 1u ? INT64_MIN : -(int64_t)mag;
        return true;
    }
    if (!desk_ctl_parse_u64_span(span, &mag) || mag > (uint64_t)INT64_MAX) return false;
    *out_val = (int64_t)mag;
    return true;
}

static bool desk_ctl_hex_nibble(unsigned char byte, uint8_t *out_nib) {
    if (byte >= '0' && byte <= '9') {
        *out_nib = desk_ctl_u8_from_u32((uint32_t)(byte - '0'));
        return true;
    }
    if (byte >= 'a' && byte <= 'f') {
        *out_nib = desk_ctl_u8_from_u32((uint32_t)(byte - 'a') + 10u);
        return true;
    }
    return false;
}

bool desk_ctl_parse_hex_bytes(desk_ctl_span span, uint8_t *out_bytes, size_t byte_len) {
    if (span.ptr == NULL || out_bytes == NULL || span.len != byte_len * 2u) return false;
    for (size_t idx = 0u; idx < byte_len; idx++) {
        uint8_t high = 0u;
        uint8_t low = 0u;
        if (!desk_ctl_hex_nibble((unsigned char)span.ptr[idx * 2u], &high) ||
            !desk_ctl_hex_nibble((unsigned char)span.ptr[idx * 2u + 1u], &low)) {
            return false;
        }
        out_bytes[idx] = desk_ctl_u8_from_u32(((uint32_t)high << 4u) | low);
    }
    return true;
}

void desk_ctl_hex_lower(const uint8_t *src, size_t byte_len, char *dst) {
    static const char digits[] = "0123456789abcdef";
    for (size_t idx = 0u; idx < byte_len; idx++) {
        dst[idx * 2u] = digits[(src[idx] >> 4u) & 0x0Fu];
        dst[idx * 2u + 1u] = digits[src[idx] & 0x0Fu];
    }
}

static size_t desk_ctl_find_space(desk_ctl_span span) {
    size_t pos = 0u;
    while (pos < span.len && span.ptr[pos] != ' ') pos++;
    return pos;
}

bool desk_ctl_take_token(desk_ctl_span *rest, desk_ctl_span *out_tok) {
    size_t pos;
    if (rest == NULL || out_tok == NULL || rest->ptr == NULL) return false;
    if (rest->len == 0u || rest->ptr[0] == ' ') return false;
    pos = desk_ctl_find_space(*rest);
    out_tok->ptr = rest->ptr;
    out_tok->len = pos;
    if (pos == rest->len) {
        rest->ptr += pos;
        rest->len = 0u;
        return true;
    }
    if (pos + 1u >= rest->len || rest->ptr[pos + 1u] == ' ') return false;
    rest->ptr += pos + 1u;
    rest->len -= pos + 1u;
    return true;
}

bool desk_ctl_file_owner_mode_ok(const desk_ctl_stat_info *info, uint32_t owner_uid) {
    if (info == NULL || info->owner_uid != owner_uid) return false;
    return (info->mode & 0022u) == 0u;
}

bool desk_ctl_dir_owner_mode_ok(const desk_ctl_stat_info *info, uint32_t owner_uid) {
    if (info == NULL || info->owner_uid != owner_uid) return false;
    return (info->mode & 0777u) == 0700u;
}

bool desk_ctl_join_path(core_str_t dir, core_str_t name, char out[324]) {
    size_t need = dir.len + 1u + name.len;
    if (dir.ptr == NULL || name.ptr == NULL || dir.len == 0u || name.len == 0u) return false;
    if (need >= 324u) return false;
    memcpy(out, dir.ptr, dir.len);
    out[dir.len] = '/';
    memcpy(out + dir.len + 1u, name.ptr, name.len);
    out[need] = '\0';
    return true;
}

#include "lib/fmt/tlshello/src/tlshello_internal.h"

static bool tlshello_cur_next_rec(tlshello_cursor *cur) {
    size_t rec_len;
    if (cur->rec_pos < cur->rec_end) {
        return true;
    }
    if (cur->rec_pos + TLSHELLO_REC_HEAD > cur->used) {
        return false;
    }
    rec_len = (size_t)tlshello_read_u16(cur->bytes + cur->rec_pos + 3u);
    cur->rec_pos += TLSHELLO_REC_HEAD;
    if (rec_len == 0u || rec_len > cur->used - cur->rec_pos) {
        return false;
    }
    cur->rec_end = cur->rec_pos + rec_len;
    return true;
}

bool tlshello_cur_byte(tlshello_cursor *cur, uint8_t *out) {
    if (cur->left == 0u || !tlshello_cur_next_rec(cur)) {
        return false;
    }
    *out = cur->bytes[cur->rec_pos];
    cur->rec_pos++;
    cur->left--;
    return true;
}

bool tlshello_cur_u16(tlshello_cursor *cur, uint32_t *out) {
    uint8_t high = 0u;
    uint8_t low = 0u;
    if (!tlshello_cur_byte(cur, &high) || !tlshello_cur_byte(cur, &low)) {
        return false;
    }
    *out = ((uint32_t)high << 8u) | (uint32_t)low;
    return true;
}

bool tlshello_cur_skip(tlshello_cursor *cur, size_t count) {
    size_t remain = count;
    if (count > cur->left) {
        return false;
    }
    while (remain > 0u) {
        size_t avail;
        size_t take;
        if (!tlshello_cur_next_rec(cur)) {
            return false;
        }
        avail = cur->rec_end - cur->rec_pos;
        take = (remain < avail) ? remain : avail;
        cur->rec_pos += take;
        cur->left -= take;
        remain -= take;
    }
    return true;
}

bool tlshello_cur_copy(tlshello_cursor *cur, char *dst, size_t count) {
    size_t idx;
    if (count > cur->left) {
        return false;
    }
    for (idx = 0u; idx < count; idx++) {
        uint8_t byte_val = 0u;
        if (!tlshello_cur_byte(cur, &byte_val)) {
            return false;
        }
        dst[idx] = (char)byte_val;
    }
    return true;
}

static bool tlshello_is_name_byte(unsigned char val) {
    if (val >= 'a' && val <= 'z') {
        return true;
    }
    if (val >= 'A' && val <= 'Z') {
        return true;
    }
    if (val >= '0' && val <= '9') {
        return true;
    }
    return val == '-' || val == '.';
}

static bool tlshello_is_digit_or_dot(unsigned char val) {
    return (val >= '0' && val <= '9') || val == '.';
}

static bool tlshello_check_name_bytes(const char *name, size_t name_len) {
    size_t idx;
    bool has_alpha_dash = false;
    for (idx = 0u; idx < name_len; idx++) {
        unsigned char val = (unsigned char)name[idx];
        if (!tlshello_is_name_byte(val)) {
            return false;
        }
        if (idx > 0u && val == '.' && name[idx - 1u] == '.') {
            return false;
        }
        if (!tlshello_is_digit_or_dot(val)) {
            has_alpha_dash = true;
        }
    }
    return has_alpha_dash;
}

static bool tlshello_check_name(const char *name, size_t name_len) {
    if (name_len == 0u || name_len > TLSHELLO_NAME_MAX) {
        return false;
    }
    if (name[0] == '.' || name[name_len - 1u] == '.') {
        return false;
    }
    return tlshello_check_name_bytes(name, name_len);
}

static tlshello_why tlshello_read_sni_name(tlshello_cursor *cur, uint32_t entry_len, tlshello_facts *facts) {
    if (entry_len == 0u) {
        return TLSHELLO_WHY_NO_NAME;
    }
    if (entry_len > TLSHELLO_NAME_MAX) {
        return tlshello_cur_skip(cur, entry_len) ? TLSHELLO_WHY_BAD_NAME : TLSHELLO_WHY_BROKEN;
    }
    if (!tlshello_cur_copy(cur, facts->name, entry_len)) {
        return TLSHELLO_WHY_BROKEN;
    }
    if (!tlshello_check_name(facts->name, entry_len)) {
        return TLSHELLO_WHY_BAD_NAME;
    }
    facts->name_len = entry_len & UINT16_MAX;
    facts->name[entry_len] = '\0';
    return TLSHELLO_WHY_NONE;
}

static tlshello_why tlshello_parse_sni_entry(tlshello_cursor *cur, uint32_t *entry_len_out,
                                             tlshello_sni_state *state) {
    uint8_t entry_type = 0u;
    uint32_t entry_len = 0u;
    if (!tlshello_cur_byte(cur, &entry_type) || !tlshello_cur_u16(cur, &entry_len)) {
        return TLSHELLO_WHY_BROKEN;
    }
    *entry_len_out = entry_len;
    if (state->entry_count == 0u) {
        state->first_type = entry_type;
    }
    state->entry_count++;
    if (state->entry_count == 1u && entry_type == 0u) {
        return TLSHELLO_WHY_NONE;
    }
    return TLSHELLO_WHY_TWO_NAMES;
}

static tlshello_why tlshello_handle_sni_item(tlshello_cursor *cur, size_t *list_left,
                                             tlshello_sni_state *state, tlshello_facts *facts) {
    uint32_t entry_len = 0u;
    tlshello_why step_why;
    if (*list_left < 3u) {
        return TLSHELLO_WHY_BROKEN;
    }
    step_why = tlshello_parse_sni_entry(cur, &entry_len, state);
    if (step_why == TLSHELLO_WHY_BROKEN || entry_len > *list_left - 3u) {
        return TLSHELLO_WHY_BROKEN;
    }
    *list_left -= 3u + entry_len;
    if (step_why == TLSHELLO_WHY_NONE) {
        state->why = tlshello_read_sni_name(cur, entry_len, facts);
        return TLSHELLO_WHY_NONE;
    }
    return tlshello_cur_skip(cur, entry_len) ? TLSHELLO_WHY_NONE : TLSHELLO_WHY_BROKEN;
}

static tlshello_why tlshello_sni_verdict(const tlshello_sni_state *state) {
    if (state->entry_count == 0u) {
        return TLSHELLO_WHY_NO_NAME;
    }
    if (state->entry_count > 1u) {
        return TLSHELLO_WHY_TWO_NAMES;
    }
    return (state->first_type != 0u) ? TLSHELLO_WHY_NO_NAME : state->why;
}

static tlshello_why tlshello_parse_sni(tlshello_cursor *cur, uint32_t ext_len, tlshello_facts *facts) {
    uint32_t list_len = 0u;
    size_t list_left;
    tlshello_sni_state state = {1u, 0u, 0u, TLSHELLO_WHY_NONE};
    if (ext_len < 2u || !tlshello_cur_u16(cur, &list_len) || list_len != ext_len - 2u) {
        return TLSHELLO_WHY_BROKEN;
    }
    list_left = list_len;
    while (list_left > 0u) {
        if (tlshello_handle_sni_item(cur, &list_left, &state, facts) == TLSHELLO_WHY_BROKEN) {
            return TLSHELLO_WHY_BROKEN;
        }
    }
    return tlshello_sni_verdict(&state);
}

static tlshello_why tlshello_dispatch_ext(tlshello_cursor *cur, uint32_t ext_len, tlshello_sni_state *sni,
                                          tlshello_facts *facts) {
    sni->ext_count++;
    if (sni->ext_count > 1u) {
        return tlshello_cur_skip(cur, ext_len) ? TLSHELLO_WHY_NONE : TLSHELLO_WHY_BROKEN;
    }
    sni->why = tlshello_parse_sni(cur, ext_len, facts);
    return (sni->why == TLSHELLO_WHY_BROKEN) ? TLSHELLO_WHY_BROKEN : TLSHELLO_WHY_NONE;
}

static tlshello_why tlshello_parse_ext(tlshello_cursor *cur, size_t *ext_left, tlshello_sni_state *sni,
                                       tlshello_facts *facts) {
    uint32_t ext_type = 0u;
    uint32_t ext_len = 0u;
    if (*ext_left < 4u || !tlshello_cur_u16(cur, &ext_type) || !tlshello_cur_u16(cur, &ext_len)) {
        return TLSHELLO_WHY_BROKEN;
    }
    if (ext_len > *ext_left - 4u) {
        return TLSHELLO_WHY_BROKEN;
    }
    *ext_left -= 4u + ext_len;
    if (ext_type == TLSHELLO_EXT_ECH || ext_type == TLSHELLO_EXT_ESNI) {
        facts->encrypted = 1u;
    }
    if (ext_type != TLSHELLO_EXT_SNI) {
        return tlshello_cur_skip(cur, ext_len) ? TLSHELLO_WHY_NONE : TLSHELLO_WHY_BROKEN;
    }
    return tlshello_dispatch_ext(cur, ext_len, sni, facts);
}

static tlshello_why tlshello_exts_verdict(const tlshello_sni_state *sni) {
    if (sni->ext_count == 0u) {
        return TLSHELLO_WHY_NO_NAME;
    }
    return (sni->ext_count > 1u) ? TLSHELLO_WHY_TWO_NAMES : sni->why;
}

static tlshello_why tlshello_parse_extensions(tlshello_cursor *cur, tlshello_facts *facts) {
    uint32_t ext_total = 0u;
    size_t ext_left;
    tlshello_sni_state sni = {0u, 0u, 0u, TLSHELLO_WHY_NONE};
    if (cur->left == 0u) {
        return TLSHELLO_WHY_NO_NAME;
    }
    if (!tlshello_cur_u16(cur, &ext_total) || ext_total != cur->left) {
        return TLSHELLO_WHY_BROKEN;
    }
    ext_left = ext_total;
    while (ext_left > 0u) {
        if (tlshello_parse_ext(cur, &ext_left, &sni, facts) == TLSHELLO_WHY_BROKEN) {
            return TLSHELLO_WHY_BROKEN;
        }
    }
    return tlshello_exts_verdict(&sni);
}

static bool tlshello_skip_sid(tlshello_cursor *cur) {
    uint8_t sid_len = 0u;
    if (!tlshello_cur_skip(cur, TLSHELLO_VER_LEN + TLSHELLO_RANDOM_LEN)) {
        return false;
    }
    if (!tlshello_cur_byte(cur, &sid_len) || sid_len > TLSHELLO_SID_MAX) {
        return false;
    }
    return tlshello_cur_skip(cur, sid_len);
}

static bool tlshello_skip_prefix(tlshello_cursor *cur) {
    uint32_t cipher_len = 0u;
    uint8_t comp_len = 0u;
    if (!tlshello_skip_sid(cur)) {
        return false;
    }
    if (!tlshello_cur_u16(cur, &cipher_len) || cipher_len < 2u || (cipher_len & 1u) != 0u) {
        return false;
    }
    if (!tlshello_cur_skip(cur, cipher_len)) {
        return false;
    }
    if (!tlshello_cur_byte(cur, &comp_len) || comp_len < 1u) {
        return false;
    }
    return tlshello_cur_skip(cur, comp_len);
}

tlshello_why tlshello_parse_body(const unsigned char *bytes, const tlshello_scan *scan, tlshello_facts *facts) {
    tlshello_cursor cur;
    size_t first_len = (size_t)tlshello_read_u16(bytes + 3u);
    cur.bytes = bytes;
    cur.rec_pos = TLSHELLO_REC_HEAD;
    cur.rec_end = TLSHELLO_REC_HEAD + first_len;
    cur.used = scan->used;
    cur.left = scan->hs_len + TLSHELLO_HS_HEAD;
    if (!tlshello_cur_skip(&cur, TLSHELLO_HS_HEAD)) {
        return TLSHELLO_WHY_BROKEN;
    }
    if (!tlshello_skip_prefix(&cur)) {
        return TLSHELLO_WHY_BROKEN;
    }
    return tlshello_parse_extensions(&cur, facts);
}

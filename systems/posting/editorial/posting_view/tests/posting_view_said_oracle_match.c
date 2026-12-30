#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"

#include <string.h>

typedef struct view_said_pub_head {
    core_str_t id_hex;
    uint64_t rev;
    char state_word[48];
    size_t word_len;
} view_said_pub_head;

static char view_said_or_upper(char letter) {
    static const char upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    unsigned char byte = 0u;
    memcpy(&byte, &letter, 1u);
    if (byte >= 'a' && byte <= 'z') return upper[byte - 'a'];
    return letter;
}

static bool view_said_or_eq_masked(core_str_t sheet_val, core_str_t cell_val) {
    if (sheet_val.len != cell_val.len) return false;
    for (size_t idx = 0u; idx < sheet_val.len; idx++) {
        unsigned char raw = 0u;
        unsigned char got = 0u;
        unsigned char want = ' ';
        memcpy(&raw, cell_val.ptr + idx, 1u);
        memcpy(&got, sheet_val.ptr + idx, 1u);
        if (raw >= 0x20u && raw != 0x7Fu) want = raw;
        if (got != want) return false;
    }
    return true;
}

static bool view_said_or_is_chan_sep(unsigned char byte) {
    return byte <= 0x20u || byte == 0x7Fu || byte == '_' || byte == '-';
}

static size_t view_said_or_emit_chan(char norm[32], size_t used, bool *pending, unsigned char byte) {
    if (*pending && used < 32u) {
        norm[used] = ' ';
        used += 1u;
        *pending = false;
    }
    if (used < 32u) {
        memcpy(norm + used, &byte, 1u);
        used += 1u;
    }
    return used;
}

static size_t view_said_or_norm_chan(core_str_t body, char norm[32]) {
    size_t used = 0u;
    bool pending = false;
    for (size_t idx = 0u; idx < body.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, body.ptr + idx, 1u);
        if (view_said_or_is_chan_sep(byte)) {
            pending = used > 0u;
        } else {
            used = view_said_or_emit_chan(norm, used, &pending, byte);
        }
    }
    return used;
}

static bool view_said_or_chan_eq(core_str_t body, core_str_t cell) {
    char norm[32];
    size_t used;
    if (cell.len == 0u || body.len == 0u || body.len > 32u) return false;
    used = view_said_or_norm_chan(body, norm);
    if (used == 0u) return false;
    norm[0] = view_said_or_upper(norm[0]);
    return used == cell.len && memcmp(norm, cell.ptr, used) == 0;
}

bool view_said_or_match_part(const view_said_row_info *info, core_str_t line) {
    static const char *const labels[9] = {
        "state: ", "needs: ", "do: ", "proposed: ", "after approve: ",
        "content_hash: ", "button: ", "place: ", "written: "};
    static const char *const cols[9] = {
        "state_says", "needs", "step", "leaves_words", "deed_words",
        "hash", "button", "goes_to", "written"};
    for (size_t idx = 0u; idx < 9u; idx++) {
        size_t need = strlen(labels[idx]);
        core_str_t cell;
        if (!view_said_or_starts(line, labels[idx])) continue;
        cell = view_said_oracle_cell(info, cols[idx]);
        return cell.len > 0u && cell.len == line.len - need &&
               memcmp(cell.ptr, line.ptr + need, cell.len) == 0;
    }
    return false;
}

static bool view_said_or_take_num(core_str_t line, size_t *pos, const char *label, uint64_t *out) {
    size_t label_len = strlen(label);
    size_t start;
    size_t end;
    bool valid = false;
    if (*pos + label_len > line.len || memcmp(line.ptr + *pos, label, label_len) != 0) return false;
    start = *pos + label_len;
    end = start;
    while (end < line.len && line.ptr[end] != ' ') end += 1u;
    *out = view_said_or_parse_u64((core_str_t){line.ptr + start, end - start}, &valid);
    *pos = end;
    return valid;
}

static void view_said_or_copy_word(core_str_t line, size_t pos, view_said_pub_head *head) {
    head->word_len = 0u;
    while (pos + head->word_len < line.len && head->word_len < sizeof head->state_word) {
        unsigned char byte = 0u;
        memcpy(&byte, line.ptr + pos + head->word_len, 1u);
        if (byte == ' ' || byte == ',') break;
        if (byte == '_') byte = ' ';
        memcpy(head->state_word + head->word_len, &byte, 1u);
        head->word_len += 1u;
    }
}

static bool view_said_or_parse_pub_line(core_str_t line, view_said_pub_head *head) {
    size_t pos = 36u;
    uint64_t chan = 0u;
    if (line.len < 42u || !view_said_or_starts(line, "pub ")) return false;
    head->id_hex = (core_str_t){line.ptr + 4u, 32u};
    if (!view_said_or_take_num(line, &pos, " rev=", &head->rev)) return false;
    if (!view_said_or_take_num(line, &pos, " ch=", &chan)) return false;
    if (pos + 7u > line.len || memcmp(line.ptr + pos, " state=", 7u) != 0) return false;
    view_said_or_copy_word(line, pos + 7u, head);
    return true;
}

static bool view_said_or_place_matches(const json_value_t *item, const view_said_pub_head *head) {
    core_str_t pid = {NULL, 0u};
    core_str_t says = {NULL, 0u};
    int64_t ver = 0;
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("id")), &pid)) return false;
    if (!json_get_i64(json_obj_get(item, core_str_from_cstr("version")), &ver)) return false;
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("says")), &says)) return false;
    return core_str_eq(pid, head->id_hex) && ver >= 0 && (uint64_t)ver == head->rev &&
           says.len >= head->word_len && memcmp(says.ptr, head->state_word, head->word_len) == 0;
}

static bool view_said_or_match_pub(const view_said_row_info *info, core_str_t line) {
    view_said_pub_head head = {0};
    size_t count = json_len(info->places);
    if (!view_said_or_parse_pub_line(line, &head)) return false;
    for (size_t idx = 0u; idx < count; idx++) {
        if (view_said_or_place_matches(json_at(info->places, idx), &head)) return true;
    }
    return false;
}

static bool view_said_or_pic_matches(const json_value_t *item, core_str_t name, core_str_t addr) {
    core_str_t pname = {NULL, 0u};
    core_str_t paddr = {NULL, 0u};
    return json_get_str(json_obj_get(item, core_str_from_cstr("name")), &pname) &&
           json_get_str(json_obj_get(item, core_str_from_cstr("picture")), &paddr) &&
           core_str_eq(pname, name) && core_str_eq(paddr, addr);
}

static bool view_said_or_match_image(const view_said_row_info *info, core_str_t body) {
    size_t gap = 0u;
    size_t count = json_len(info->pics);
    if ((info->unread & 256u) != 0u) return false;
    while (gap < body.len && body.ptr[gap] != ' ') gap += 1u;
    if (gap == 0u || gap + 1u >= body.len) return false;
    for (size_t idx = 0u; idx < count; idx++) {
        if (view_said_or_pic_matches(json_at(info->pics, idx), (core_str_t){body.ptr, gap},
                                     (core_str_t){body.ptr + gap + 1u, body.len - gap - 1u})) {
            return true;
        }
    }
    return false;
}

static bool view_said_or_match_blob(const view_said_row_info *info, core_str_t body) {
    size_t marker = 0u;
    uint64_t bytes;
    bool valid = false;
    if ((info->unread & 128u) != 0u) return false;
    for (size_t idx = 0u; idx + 7u <= body.len; idx++) {
        if (memcmp(body.ptr + idx, " bytes=", 7u) == 0) marker = idx + 7u;
    }
    if (marker == 0u) return false;
    bytes = view_said_or_parse_u64((core_str_t){body.ptr + marker, body.len - marker}, &valid);
    return valid && bytes == (uint64_t)view_said_oracle_cell(info, "text").len;
}

static bool view_said_or_match_images(const view_said_row_info *info, core_str_t body) {
    size_t count = 1u;
    if ((info->unread & 256u) != 0u) return false;
    if (view_said_or_eq(body, "none")) return json_len(info->pics) == 0u;
    if (body.len == 0u) return false;
    for (size_t idx = 0u; idx < body.len; idx++) {
        if (body.ptr[idx] == ',') count += 1u;
    }
    return count == json_len(info->pics);
}

static bool view_said_or_match_more_pubs(const view_said_row_info *info, core_str_t line) {
    bool valid = false;
    uint64_t num = view_said_or_parse_u64((core_str_t){line.ptr + 18u, line.len - 18u}, &valid);
    return valid && num > 0u && num == view_said_oracle_rest_places(info);
}

static bool view_said_or_match_fact_more(const view_said_row_info *info, core_str_t line) {
    if (view_said_or_starts(line, "channel_name: ")) {
        return view_said_or_chan_eq((core_str_t){line.ptr + 14u, line.len - 14u},
                                    view_said_oracle_cell(info, "channel"));
    }
    if (view_said_or_starts(line, "text_blob: ")) {
        return view_said_or_match_blob(info, (core_str_t){line.ptr + 11u, line.len - 11u});
    }
    if (view_said_or_starts(line, "images: ")) {
        return view_said_or_match_images(info, (core_str_t){line.ptr + 8u, line.len - 8u});
    }
    if (view_said_or_starts(line, "image: ")) {
        return view_said_or_match_image(info, (core_str_t){line.ptr + 7u, line.len - 7u});
    }
    if (view_said_or_starts(line, "pub ")) return view_said_or_match_pub(info, line);
    if (view_said_or_starts(line, "more_publications=")) return view_said_or_match_more_pubs(info, line);
    return false;
}

static bool view_said_or_match_lang(const view_said_row_info *info, core_str_t line) {
    core_str_t cell = view_said_oracle_cell(info, "lang");
    return cell.len == 2u && line.len == 8u &&
           view_said_or_upper(cell.ptr[0]) == view_said_or_upper(line.ptr[6]) &&
           view_said_or_upper(cell.ptr[1]) == view_said_or_upper(line.ptr[7]);
}

static bool view_said_or_match_fact_head(const view_said_row_info *info, core_str_t line) {
    bool valid = false;
    if (view_said_or_starts(line, "post: ")) {
        return core_str_eq(view_said_oracle_cell(info, "post"), (core_str_t){line.ptr + 6u, line.len - 6u});
    }
    if (view_said_or_starts(line, "event: ")) {
        return core_str_eq(view_said_oracle_cell(info, "event"), (core_str_t){line.ptr + 7u, line.len - 7u});
    }
    if (view_said_or_starts(line, "channel: ")) {
        const uint64_t number = view_said_or_parse_u64((core_str_t){line.ptr + 9u, line.len - 9u}, &valid);
        return valid && number > 0u && view_said_oracle_cell(info, "channel").len > 0u;
    }
    if (view_said_or_starts(line, "lang: ")) return view_said_or_match_lang(info, line);
    if (view_said_or_starts(line, "revision: ")) {
        return core_str_eq(view_said_oracle_cell(info, "revision"), (core_str_t){line.ptr + 10u, line.len - 10u});
    }
    return false;
}

static bool view_said_or_match_event_fact(const view_said_row_info *info, core_str_t line) {
    if (view_said_or_starts(line, "title: ")) {
        core_str_t cell = view_said_oracle_cell(info, "title");
        return (info->unread & 4u) == 0u && cell.len > 0u &&
               view_said_or_eq_masked((core_str_t){line.ptr + 7u, line.len - 7u}, cell);
    }
    if (view_said_or_starts(line, "date: ")) {
        return (info->unread & 8u) == 0u && view_said_oracle_cell(info, "day").len > 0u;
    }
    if (view_said_or_starts(line, "starts: ")) {
        return (info->unread & 16u) == 0u && view_said_oracle_cell(info, "starts").len > 0u;
    }
    if (view_said_or_starts(line, "ends: ")) {
        return (info->unread & 16u) == 0u && view_said_oracle_cell(info, "ends").len > 0u;
    }
    return false;
}

bool view_said_or_match_fact(const view_said_row_info *info, core_str_t line) {
    return view_said_or_match_fact_head(info, line) ||
           view_said_or_match_event_fact(info, line) ||
           view_said_or_match_fact_more(info, line);
}

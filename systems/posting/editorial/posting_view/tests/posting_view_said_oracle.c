#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

enum {
    VIEW_SAID_OR_JSON_ROOM = 65536,
    VIEW_SAID_OR_CLEAN_ROOM = 32768,
    VIEW_SAID_OR_ARENA_ROOM = 65536
};

static const uint64_t view_said_or_conn = 13835058055282163719u;

static posting_view_scratch view_said_or_scratch;
static posting_parts view_said_or_parts;
static char view_said_or_sheet[POSTING_VIEW_SHOW_MAX];
static char view_said_or_digits[ROWS_DIGITS_BYTES];
static char view_said_or_json[VIEW_SAID_OR_JSON_ROOM];
static char view_said_or_clean[VIEW_SAID_OR_CLEAN_ROOM];
static _Alignas(16) unsigned char view_said_or_arena_mem[VIEW_SAID_OR_ARENA_ROOM];
static json_writer_t view_said_or_writer;
static rows_data view_said_or_data;

static const char *const VIEW_SAID_OR_RULES[VIEW_SAID_RULE_COUNT] = {
    "cut: none", "publications: none", "publications:", "state: ", "needs: ", "do: ",
    "proposed: ", "after approve: ", "content_hash: ", "button: ", "place: ", "written: ",
    "post: ", "event: ", "channel: ", "lang: ", "revision: ", "title: ", "date: ",
    "starts: ", "ends: ", "channel_name: ", "text_blob: ", "images: ", "image: ",
    "pub ", "more_publications=", "plan lost", "not sent", "refused: ", "week: ",
    "unseen: ", "hidden: ", "online: ", "no room: ", "not settled: ", "wait: ",
    "cannot go out: ", "This post has no text, as the form of its route says:",
    "picture: ", "cut: ", "kept: ", "choose: ", "check: ", "edited_text_new_time", "new_text",
};

const char *view_said_oracle_rule(uint32_t index) {
    return index < VIEW_SAID_RULE_COUNT ? VIEW_SAID_OR_RULES[index] : "";
}

static core_str_t view_said_or_clean_fn(void *ctx, uint8_t kind, core_str_t text) {
    (void)ctx;
    (void)kind;
    return text;
}

bool view_said_or_starts(core_str_t text, const char *prefix) {
    size_t need = strlen(prefix);
    return text.len >= need && memcmp(text.ptr, prefix, need) == 0;
}

bool view_said_or_eq(core_str_t text, const char *word) {
    size_t need = strlen(word);
    return text.len == need && memcmp(text.ptr, word, need) == 0;
}

uint64_t view_said_or_parse_u64(core_str_t text, bool *valid) {
    uint64_t val = 0u;
    *valid = false;
    if (text.len == 0u) return 0u;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        uint64_t digit;
        memcpy(&byte, text.ptr + idx, 1u);
        if (byte < '0' || byte > '9') return 0u;
        digit = (uint64_t)(byte - '0');
        if (val > (UINT64_MAX - digit) / 10u) return 0u;
        val = val * 10u + digit;
    }
    *valid = true;
    return val;
}

core_str_t view_said_oracle_cell(const view_said_row_info *info, const char *name) {
    return rows_data_text(&view_said_or_data, info->place, core_str_from_cstr(name), view_said_or_digits);
}

uint64_t view_said_oracle_rest_places(const view_said_row_info *info) {
    return rows_data_rest(&view_said_or_data, info->place, POSTING_COLUMNS_SHAPE_PLACE);
}

static bool view_said_or_write_json(core_arena_t *arena, view_said_row_info *info) {
    rows_words words = {.place = view_said_or_clean, .capacity = sizeof view_said_or_clean,
                        .shown = view_said_or_clean_fn, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    if (!rows_data_open(&view_said_or_data, info->tail, info->tail_bytes, &posting_columns_show_table)) return false;
    if (!rows_data_next(&view_said_or_data, &info->place)) return false;
    if (!core_buf_init(&out, view_said_or_json, sizeof view_said_or_json)) return false;
    if (!json_w_init(&view_said_or_writer, &out)) return false;
    if (!rows_data_write(&view_said_or_data, info->place, &words, &view_said_or_writer)) return false;
    core_arena_init(arena, view_said_or_arena_mem, sizeof view_said_or_arena_mem);
    return json_parse(arena, core_buf_str(&out), NULL, &info->root, NULL) == JSON_OK;
}

static void view_said_or_fill_info(view_said_row_info *info) {
    bool valid = false;
    info->notes = json_obj_get(info->root, core_str_from_cstr("notes"));
    info->places = json_obj_get(info->root, core_str_from_cstr("places"));
    info->pics = json_obj_get(info->root, core_str_from_cstr("pictures"));
    info->unread = view_said_or_parse_u64(view_said_oracle_cell(info, "unread"), &valid);
    info->can_approve = view_said_or_parse_u64(view_said_oracle_cell(info, "can_approve"), &valid);
}

bool view_said_oracle_render(posting_view_bench *bench, core_arena_t *arena, view_said_row_info *info) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = view_said_or_conn, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    *info = (view_said_row_info){0};
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(bench, &ans, NULL, 0u) != EVTEST_OK) return false;
    if (!evtest_output(&bench->kit.bench, 0u, &head, &payload) || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&info->fixed, payload, sizeof info->fixed);
    info->tail = payload + CALL_REPLY_BYTES;
    info->tail_bytes = head.len - CALL_REPLY_BYTES;
    if (!view_said_or_write_json(arena, info)) return false;
    view_said_or_fill_info(info);
    return true;
}

static bool view_said_or_find_note(const view_said_row_info *info, const char *want_id,
                                   const char *want_text, bool prefix) {
    size_t count = json_len(info->notes);
    for (size_t idx = 0u; idx < count; idx++) {
        const json_value_t *item = json_at(info->notes, idx);
        core_str_t got_id = {NULL, 0u};
        core_str_t got_text = {NULL, 0u};
        if (!json_get_str(json_obj_get(item, core_str_from_cstr("id")), &got_id)) continue;
        if (!json_get_str(json_obj_get(item, core_str_from_cstr("text")), &got_text)) continue;
        if (!view_said_or_eq(got_id, want_id)) continue;
        if (prefix ? view_said_or_starts(got_text, want_text) : view_said_or_eq(got_text, want_text)) return true;
    }
    return false;
}

bool view_said_oracle_has_note(const view_said_row_info *info, const char *want_id, const char *want_text) {
    return view_said_or_find_note(info, want_id, want_text, false);
}

bool view_said_oracle_has_note_prefix(const view_said_row_info *info, const char *want_id, const char *prefix) {
    return view_said_or_find_note(info, want_id, prefix, true);
}

static bool view_said_or_has_hex32(core_str_t text) {
    size_t run = 0u;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        bool is_hex;
        memcpy(&byte, text.ptr + idx, 1u);
        is_hex = (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
        run = is_hex ? run + 1u : 0u;
        if (run == 32u) return true;
    }
    return false;
}

bool view_said_oracle_places_clean(const view_said_row_info *info) {
    size_t count = json_len(info->places);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t says = {NULL, 0u};
        if (!json_get_str(json_obj_get(json_at(info->places, idx), core_str_from_cstr("says")), &says)) continue;
        if (view_said_or_has_hex32(says)) return false;
        for (size_t pos = 0u; pos < says.len; pos++) {
            if (says.ptr[pos] == '=') return false;
        }
    }
    return true;
}

static bool view_said_or_in_notes(const view_said_row_info *info, core_str_t sentence) {
    size_t count = json_len(info->notes);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t got = {NULL, 0u};
        if (json_get_str(json_obj_get(json_at(info->notes, idx), core_str_from_cstr("text")), &got) &&
            core_str_eq(got, sentence)) {
            return true;
        }
    }
    return false;
}

static uint64_t view_said_or_mark_rule(core_str_t line, uint64_t mask) {
    for (uint32_t idx = 0u; idx < VIEW_SAID_RULE_COUNT; idx++) {
        if (idx < 3u) {
            if (view_said_or_eq(line, VIEW_SAID_OR_RULES[idx])) return mask | (1ULL << idx);
        } else if (view_said_or_starts(line, VIEW_SAID_OR_RULES[idx])) {
            return mask | (1ULL << idx);
        }
    }
    return mask;
}

static bool view_said_or_check_line(const view_said_row_info *info, core_str_t line, uint64_t *mask) {
    bool covered;
    *mask = view_said_or_mark_rule(line, *mask);
    if (view_said_or_eq(line, "cut: none") || view_said_or_eq(line, "publications: none") ||
        view_said_or_eq(line, "publications:")) {
        return true;
    }
    if (view_said_or_starts(line, "cannot go out: ")) {
        core_str_t body = {line.ptr + 15u, line.len - 15u};
        if (core_str_eq(view_said_oracle_cell(info, "needs"), body) && !view_said_or_in_notes(info, line)) {
            return true;
        }
    }
    covered = view_said_or_in_notes(info, line) || view_said_or_match_part(info, line) ||
              view_said_or_match_fact(info, line);
    return covered || (info->unread & POSTING_COLUMNS_UNREAD_SENTENCE) != 0u;
}

static size_t view_said_or_line_end(const posting_view_buf *sheet, size_t start) {
    size_t end = start;
    while (end < sheet->used && sheet->data[end] != '\n') end += 1u;
    return end;
}

uint32_t view_said_oracle_count_bits(uint64_t mask) {
    uint32_t count = 0u;
    while (mask != 0u) {
        uint64_t bit = mask & 1u;
        count += bit != 0u ? 1u : 0u;
        mask >>= 1u;
    }
    return count;
}

static size_t view_said_or_take_cont(const posting_view_buf *sheet, size_t next, size_t *end) {
    while (next + 1u < sheet->used && sheet->data[next] == '|' && sheet->data[next + 1u] == ' ') {
        *end = view_said_or_line_end(sheet, next);
        next = *end < sheet->used ? *end + 1u : *end;
    }
    return next;
}

static bool view_said_or_scan_sheet(const posting_view_buf *sheet, const view_said_row_info *info,
                                    uint64_t *mask, const char **why_out) {
    size_t offset = 0u;
    while (offset < sheet->used) {
        size_t end = view_said_or_line_end(sheet, offset);
        core_str_t first = {sheet->data + offset, end - offset};
        size_t next = end < sheet->used ? end + 1u : end;
        if (view_said_or_eq(first, "text:") || view_said_or_eq(first, "text: none")) break;
        next = view_said_or_take_cont(sheet, next, &end);
        if (end > offset && !view_said_or_check_line(info, (core_str_t){sheet->data + offset, end - offset}, mask)) {
            *why_out = "sentence missing without bit 2048";
            return false;
        }
        offset = next;
    }
    return true;
}

static posting_view_facts view_said_or_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static bool view_said_or_check_row(const view_said_row_info *info, const char **why_out) {
    if (info->unread != 0u && info->can_approve != 0u) {
        *why_out = "unread with can_approve";
        return false;
    }
    if (!view_said_oracle_places_clean(info)) {
        *why_out = "dirty place says";
        return false;
    }
    return true;
}

bool view_said_oracle_verify(posting_view_bench *bench, uint64_t *mask_inout, const char **why_out) {
    posting_view_facts facts = view_said_or_facts();
    posting_view_buf sheet = {.data = view_said_or_sheet, .cap = sizeof view_said_or_sheet, .parts = &view_said_or_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    core_arena_t arena;
    view_said_row_info info;
    view_said_or_parts = (posting_parts){0};
    *why_out = "ok";
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (!posting_view_show_sheet(&facts, &view_said_or_scratch, post_id, &sheet)) {
        *why_out = "sheet failed";
        return false;
    }
    if (!view_said_oracle_render(bench, &arena, &info)) {
        *why_out = "render failed";
        return false;
    }
    if (!view_said_or_check_row(&info, why_out)) return false;
    return view_said_or_scan_sheet(&sheet, &info, mask_inout, why_out);
}

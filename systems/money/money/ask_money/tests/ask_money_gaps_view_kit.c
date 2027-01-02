#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/ask_money/tests/ask_money_gaps_view_kit.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { GVK_ROW_BYTES = 8192, GVK_JSON_BYTES = 16384, GVK_ARENA_BYTES = 32768 };

static unsigned char gvk_row[GVK_ROW_BYTES];
static char gvk_json[GVK_JSON_BYTES];
static char gvk_words[GVK_JSON_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char gvk_arena_buf[GVK_ARENA_BYTES];

static core_str_t gvk_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool gvk_write_json(uint32_t bytes, core_buf_t *out) {
    const rows_words words = {.place = gvk_words, .capacity = sizeof gvk_words - 1u,
                              .shown = gvk_shown, .broken = core_str_from_cstr("BROKEN")};
    rows_data data;
    rows_place row = {0};
    json_writer_t writer;
    if (!rows_data_open(&data, gvk_row, bytes, &view_gaps_sheet_table)) return false;
    if (!rows_data_next(&data, &row)) return false;
    if (!json_w_init(&writer, out) || !rows_data_write(&data, row, &words, &writer)) return false;
    return json_w_done(&writer);
}

static const json_value_t *gvk_parse_first(const gaps_view_scene *scene, core_arena_t *arena) {
    view_gaps_sheet_read read = {.book = scene->book, .venue = scene->venue, .month = scene->month,
                                 .gaps = scene->gaps, .first = scene->first,
                                 .part = VIEW_GAPS_PART_QUESTIONS, .limit = 1u};
    core_buf_t out;
    const json_value_t *root = NULL;
    uint32_t bytes = 0u;
    if (!view_gaps_sheet_collect(&read, gvk_row, sizeof gvk_row, &bytes) || bytes == 0u) return NULL;
    CORE_BUF_START(&out, gvk_json);
    if (!gvk_write_json(bytes, &out)) return NULL;
    if (json_parse(arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
    return root;
}

static bool gvk_counted_unit(core_str_t unit) {
    return core_str_eq(unit, core_str_from_cstr("hours")) || core_str_eq(unit, core_str_from_cstr("people"));
}

static void gvk_write_entry(core_buf_t *body, int64_t place, bool by_money, bool asks_vat) {
    core_buf_put_str(body, core_str_from_cstr("{\"place\":"));
    core_buf_put_u64(body, (uint64_t)place);
    core_buf_put_str(body, core_str_from_cstr(by_money ? ",\"amount\":100" : ",\"number\":2"));
    if (asks_vat) core_buf_put_str(body, core_str_from_cstr(",\"vat\":9"));
    core_buf_put_char(body, '}');
}

static bool gvk_append_field(core_buf_t *body, const json_value_t *field, bool first) {
    int64_t place = 0;
    core_str_t unit = {0};
    bool asks_vat = false;
    bool by_money;
    if (!json_get_i64(json_obj_get(field, core_str_from_cstr("id")), &place)) return false;
    if (!json_get_str(json_obj_get(field, core_str_from_cstr("unit")), &unit)) return false;
    if (!json_get_bool(json_obj_get(field, core_str_from_cstr("asks_vat")), &asks_vat)) return false;
    by_money = core_str_eq(unit, core_str_from_cstr("money"));
    if (!by_money && !gvk_counted_unit(unit)) return false;
    if (!first) core_buf_put_char(body, ',');
    gvk_write_entry(body, place, by_money, asks_vat);
    return !core_buf_overflow(body);
}

static bool gvk_fill_answers(const json_value_t *fields, gaps_view_answer *out) {
    size_t len = json_type(fields) == JSON_ARRAY ? json_len(fields) : 0u;
    core_buf_t body;
    if (len == 0u || len > COSTS_GAP_LINES_MAX) return false;
    core_buf_start(&body, out->body, sizeof out->body - 1u);
    core_buf_put_str(&body, core_str_from_cstr("\"answers\":["));
    for (size_t idx = 0u; idx < len; idx++) {
        if (!gvk_append_field(&body, json_at(fields, idx), idx == 0u)) return false;
    }
    core_buf_put_char(&body, ']');
    out->body[core_buf_len(&body)] = '\0';
    return !core_buf_overflow(&body);
}

static bool gvk_read_question(const json_value_t *root, gaps_view_answer *out) {
    core_str_t gap_id = {0};
    core_str_t kind = {0};
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("id")), &gap_id)) return false;
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("kind")), &kind)) return false;
    if (core_str_eq(kind, core_str_from_cstr("done"))) return true;
    if (gap_id.len == 0u || gap_id.len >= COSTS_GAP_KEY_BYTES) return false;
    memcpy(out->key, gap_id.ptr, gap_id.len);
    out->has_question = true;
    return true;
}

bool gaps_view_build_answer(const gaps_view_scene *scene, bool use_usual, gaps_view_answer *out) {
    core_arena_t arena;
    const json_value_t *root;
    bool suggested = false;
    memset(out, 0, sizeof *out);
    CORE_ARENA_START(&arena, gvk_arena_buf);
    root = gvk_parse_first(scene, &arena);
    if (root == NULL || !gvk_read_question(root, out)) return false;
    if (!out->has_question) return true;
    if (json_get_bool(json_obj_get(root, core_str_from_cstr("suggested")), &suggested)) out->suggested = suggested;
    if (use_usual && out->suggested) {
        (void)snprintf(out->body, sizeof out->body, "\"usual\":true");
        return true;
    }
    return gvk_fill_answers(json_obj_get(root, core_str_from_cstr("fields")), out);
}

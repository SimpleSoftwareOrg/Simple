#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

enum { KNOWHOW_COLUMNS_PERSON_BYTES = 24, KNOWHOW_COLUMNS_PREFIX_BYTES = 16 };

typedef struct knowhow_columns_plan {
    uint32_t words_bytes;
    uint32_t next;
    uint32_t emitted;
    bool has_next;
    uint8_t reserved[3];
} knowhow_columns_plan;

static void knowhow_columns_save_piece(knowhow_columns_piece_info *info, const knowhow_piece *piece) {
    info->start = piece->start;
    info->bytes = piece->bytes;
    info->number = piece->number;
    info->kind = piece->kind;
    info->found = 1u;
    info->continued = piece->continued ? 1u : 0u;
    info->is_step = piece->kind == KNOWHOW_PIECE_STEP ? 1u : 0u;
}

uint32_t knowhow_columns_find_piece(core_str_t steps, core_str_t body, uint32_t target,
                                    knowhow_columns_piece_info *info) {
    knowhow_pieces walk;
    knowhow_piece piece;
    uint32_t index = 0;
    if (info != NULL) memset(info, 0, sizeof *info);
    knowhow_pieces_open(&walk, steps, body);
    while (knowhow_pieces_next(&walk, &piece)) {
        if (info != NULL && index == target) knowhow_columns_save_piece(info, &piece);
        index++;
    }
    if (info != NULL) info->total = index;
    return index;
}

static core_str_t knowhow_columns_person_label(char fallback[KNOWHOW_COLUMNS_PERSON_BYTES], core_str_t name, uint32_t person) {
    core_buf_t temp;
    if (name.len > 0u) return name;
    if (!core_buf_init(&temp, fallback, KNOWHOW_COLUMNS_PERSON_BYTES)) return (core_str_t){NULL, 0};
    core_buf_put_str(&temp, core_str_from_cstr("person "));
    core_buf_put_u64(&temp, person);
    return core_buf_str(&temp);
}

bool knowhow_columns_add_reader(core_buf_t *buffer, core_str_t name, uint32_t person) {
    char fallback[KNOWHOW_COLUMNS_PERSON_BYTES];
    core_str_t shown = knowhow_columns_person_label(fallback, name, person);
    size_t gap = 0;
    if (buffer == NULL || shown.len == 0u) return false;
    gap = core_buf_len(buffer) > 0u ? 2u : 0u;
    if (shown.len > KNOWHOW_COLUMNS_READERS_SHOWN) return false;
    if (core_buf_len(buffer) + gap > KNOWHOW_COLUMNS_READERS_SHOWN - shown.len) return false;
    if (gap > 0u) core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_str(buffer, shown);
    return true;
}

static size_t knowhow_columns_piece_prefix(const knowhow_piece *piece, char prefix[KNOWHOW_COLUMNS_PREFIX_BYTES]) {
    core_buf_t buffer;
    if (piece->continued || !core_buf_init(&buffer, prefix, KNOWHOW_COLUMNS_PREFIX_BYTES)) return 0;
    if (piece->kind == KNOWHOW_PIECE_POINT && piece->number == 0u) {
        prefix[0] = '-';
        prefix[1] = ' ';
        return 2;
    }
    if (piece->kind == KNOWHOW_PIECE_STEP || piece->kind == KNOWHOW_PIECE_POINT) {
        core_buf_put_u64(&buffer, piece->number);
        core_buf_put_str(&buffer, core_str_from_cstr(". "));
        return core_buf_len(&buffer);
    }
    return 0;
}

static bool knowhow_columns_format_piece(const knowhow_columns_detail *detail, const knowhow_piece *piece,
                                         core_str_t *words) {
    core_str_t base = piece->kind == KNOWHOW_PIECE_STEP ? detail->steps : detail->body;
    char prefix[KNOWHOW_COLUMNS_PREFIX_BYTES];
    size_t prefix_len = 0;
    size_t plain_len = 0;
    if (detail->plain_buf == NULL || piece->start > base.len || piece->bytes > base.len - piece->start) return false;
    prefix_len = knowhow_columns_piece_prefix(piece, prefix);
    if (detail->plain_room <= prefix_len) return false;
    plain_len = knowhow_pieces_plain((core_str_t){base.ptr + piece->start, piece->bytes},
                                     detail->plain_buf + prefix_len, detail->plain_room - prefix_len);
    if (detail->plain_out != NULL) (*detail->plain_out)++;
    if (plain_len == 0u) return false;
    if (prefix_len > 0u) memcpy(detail->plain_buf, prefix, prefix_len);
    *words = (core_str_t){detail->plain_buf, prefix_len + plain_len};
    return true;
}

static bool knowhow_columns_plan_one(const knowhow_columns_detail *detail, const knowhow_piece *piece,
                                     uint32_t index, knowhow_columns_plan *plan) {
    core_str_t words;
    if (!knowhow_columns_format_piece(detail, piece, &words)) return false;
    if (plan->emitted > 0u &&
        (plan->emitted >= KNOWHOW_COLUMNS_LOOK_PIECES ||
         words.len > KNOWHOW_COLUMNS_LOOK_BYTES ||
         plan->words_bytes > KNOWHOW_COLUMNS_LOOK_BYTES - words.len)) {
        plan->has_next = true;
        plan->next = index;
        return true;
    }
    plan->words_bytes += words.len & UINT32_MAX;
    plan->emitted++;
    return false;
}

static uint32_t knowhow_columns_plan_pieces(const knowhow_columns_detail *detail, knowhow_columns_plan *plan) {
    knowhow_pieces walk;
    knowhow_piece piece;
    uint32_t index = 0;
    bool stopped = false;
    knowhow_pieces_open(&walk, detail->steps, detail->body);
    while (knowhow_pieces_next(&walk, &piece)) {
        if (detail->walked_out != NULL) (*detail->walked_out)++;
        if (index >= detail->start_piece && !stopped) {
            stopped = knowhow_columns_plan_one(detail, &piece, index, plan);
        }
        index++;
    }
    return index;
}

static void knowhow_columns_put_detail_extra(rows *builder, const knowhow_columns_detail *detail,
                                             const knowhow_columns_plan *plan, uint32_t total) {
    if (detail->archived != 0u) {
        knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_STATE, KNOWHOW_COLUMNS_KEY_STATE_WORDS,
                                  KNOWHOW_COLUMNS_STATE_ARCHIVED);
    }
    if (detail->checked_day != 0) {
        rows_signed(builder, KNOWHOW_COLUMNS_KEY_CHECKED_ON, detail->checked_day);
        rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_CHECKED_VERSION, detail->checked_version);
        knowhow_columns_put_named_key(builder, KNOWHOW_COLUMNS_KEY_CHECKED_BY, detail->checker_name, detail->checker);
    }
    if (detail->readers.len > 0u) {
        rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_READERS, detail->readers, ROWS_MASK_SPACE);
    }
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_MAY_CHANGE, detail->may_change != 0u ? 1u : 0u);
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_PIECES, total);
    if (plan->has_next) rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_NEXT, plan->next);
}

static void knowhow_columns_emit_one_piece(rows *builder, const knowhow_columns_detail *detail,
                                           const knowhow_piece *piece, uint32_t index) {
    core_str_t words;
    uint16_t inner = piece->kind == KNOWHOW_PIECE_HEADING ? KNOWHOW_COLUMNS_SHAPE_HEADING : KNOWHOW_COLUMNS_SHAPE_BODY;
    if (!knowhow_columns_format_piece(detail, piece, &words)) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PIECE);
    knowhow_columns_put_id_value(builder, index);
    rows_begin(builder, inner);
    knowhow_columns_put_id_value(builder, index);
    rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_WORDS, words, ROWS_MASK_SPACE);
}

static void knowhow_columns_emit_pieces(rows *builder, const knowhow_columns_detail *detail,
                                        const knowhow_columns_plan *plan, uint32_t total) {
    knowhow_pieces walk;
    knowhow_piece piece;
    uint32_t index = 0;
    uint32_t limit = plan->has_next ? plan->next : total;
    knowhow_pieces_open(&walk, detail->steps, detail->body);
    while (index < limit && knowhow_pieces_next(&walk, &piece)) {
        if (detail->walked_out != NULL) (*detail->walked_out)++;
        if (index >= detail->start_piece) knowhow_columns_emit_one_piece(builder, detail, &piece, index);
        index++;
    }
}

void knowhow_columns_put_detail(rows *builder, const knowhow_columns_detail *detail) {
    knowhow_columns_plan plan = {0};
    uint32_t total = 0;
    if (builder == NULL || detail == NULL || detail->article == NULL) return;
    total = knowhow_columns_plan_pieces(detail, &plan);
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_ARTICLE);
    knowhow_columns_put_article_cells(builder, detail->article);
    knowhow_columns_put_detail_extra(builder, detail, &plan, total);
    knowhow_columns_emit_pieces(builder, detail, &plan, total);
}

void knowhow_columns_put_link_row(rows *builder, const knowhow_columns_link_item *link) {
    if (builder == NULL || link == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINK);
    knowhow_columns_put_head(builder, link->article, link->has_text != 0u, link->title);
    if (link->archived != 0u) {
        knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_LINK_STATE, KNOWHOW_COLUMNS_KEY_LINK_STATE_WORDS,
                                  KNOWHOW_COLUMNS_STATE_ARCHIVED);
    }
}

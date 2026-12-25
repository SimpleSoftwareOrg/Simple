#include <stdlib.h>
#include <string.h>

#include "lib/view/facelist/face_detail.h"
#include "lib/view/screendoc/screendoc.h"

enum {
    DFUZZ_OUTER_COLS = 14,
    DFUZZ_INNER_COLS = 6,
    DFUZZ_LISTS = 3,
    DFUZZ_MAX_COLS = DFUZZ_OUTER_COLS + DFUZZ_LISTS * DFUZZ_INNER_COLS,
    DFUZZ_NAME_BYTES = 8,
    DFUZZ_DOC_BYTES = 16384,
    DFUZZ_ARENA_BYTES = 524288,
    DFUZZ_SHAPE = 1,
    DFUZZ_KINDS = 11,
    DFUZZ_CLASSES = 9,
    DFUZZ_RANKS = 3
};

static char dfuzz_col_names[DFUZZ_MAX_COLS][DFUZZ_NAME_BYTES];
static char dfuzz_labels[DFUZZ_MAX_COLS][DFUZZ_NAME_BYTES];
static char dfuzz_list_names[DFUZZ_LISTS][DFUZZ_NAME_BYTES];
static char dfuzz_list_titles[DFUZZ_LISTS][DFUZZ_NAME_BYTES];
static rows_field dfuzz_fields[DFUZZ_MAX_COLS];
static rows_list dfuzz_lists[DFUZZ_LISTS];
static face_detail_list dfuzz_specs[DFUZZ_LISTS];
static char dfuzz_doc[DFUZZ_DOC_BYTES];
static char dfuzz_reasons[SCREENDOC_REASONS_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char dfuzz_arena[DFUZZ_ARENA_BYTES];
static screendoc dfuzz_parsed;
static rows_table dfuzz_table;
static face_detail_ask dfuzz_ask;
static face_detail_plan dfuzz_plan;
static screendoc_read dfuzz_read;
static screendoc_rules dfuzz_rules;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void face_detail_fuzz_need(bool holds) {
    if (!holds) abort();
}

static uint8_t face_detail_fuzz_byte(const uint8_t *data, size_t size, size_t place) {
    return size > 0 ? data[place % size] : 0;
}

static void face_detail_fuzz_token(char out[DFUZZ_NAME_BYTES], char mid, uint32_t index) {
    out[0] = 'q';
    out[1] = mid;
    out[2] = (char)('a' + (index % 26));
    out[3] = (char)('a' + ((index / 26) % 26));
    out[4] = '\0';
}

static void face_detail_fuzz_set_field(uint32_t slot, uint16_t shape, uint8_t key, uint8_t seed) {
    uint8_t kind = (uint8_t)(1 + (seed % DFUZZ_KINDS));
    uint8_t rank = (uint8_t)(1 + ((seed >> 2U) % DFUZZ_RANKS));
    uint8_t class_num = (uint8_t)(1 + ((seed >> 4U) % DFUZZ_CLASSES));
    face_detail_fuzz_token(dfuzz_col_names[slot], 'k', slot);
    face_detail_fuzz_token(dfuzz_labels[slot], 'w', slot);
    dfuzz_fields[slot] = (rows_field){
        .name = dfuzz_col_names[slot],
        .label = dfuzz_labels[slot],
        .shape = shape,
        .key = key,
        .kind = kind,
        .rank = rank,
        .class = class_num,
    };
}

static bool face_detail_fuzz_shown_kind(uint8_t kind) {
    return kind != ROWS_COLUMN_IDENTITY && kind != ROWS_COLUMN_LINK && kind != ROWS_COLUMN_SWITCH && kind != ROWS_COLUMN_PICTURE;
}

static bool face_detail_fuzz_pair_taken(uint32_t start, uint32_t slot, uint8_t key) {
    for (uint32_t check = start; check < slot; check++) {
        if (dfuzz_fields[check].words_of == key) return true;
    }
    return false;
}

static void face_detail_fuzz_maybe_pair(uint32_t start, uint32_t slot, uint8_t seed) {
    if ((seed & 0x80U) == 0 || dfuzz_fields[slot].kind != ROWS_COLUMN_WORDS || slot == start) return;
    for (uint32_t prev = start; prev < slot; prev++) {
        rows_field *target = &dfuzz_fields[prev];
        if (target->kind < ROWS_COLUMN_NUMBER || target->kind > ROWS_COLUMN_STATE || target->words_of != 0) continue;
        if (face_detail_fuzz_pair_taken(start, slot, target->key)) continue;
        dfuzz_fields[slot].words_of = target->key;
        dfuzz_fields[slot].class = target->class;
        memcpy(dfuzz_labels[slot], dfuzz_labels[prev], DFUZZ_NAME_BYTES);
        return;
    }
}

static const char *face_detail_fuzz_outer(const uint8_t *data, size_t size, uint32_t *col_out) {
    uint32_t count = 1 + (face_detail_fuzz_byte(data, size, 0) % DFUZZ_OUTER_COLS);
    bool make_id = (face_detail_fuzz_byte(data, size, 1) & 1U) != 0;
    const char *says = NULL;
    for (uint32_t index = 0; index < count; index++) {
        uint8_t seed = face_detail_fuzz_byte(data, size, 2 + index);
        face_detail_fuzz_set_field(index, DFUZZ_SHAPE, (uint8_t)(index + 1), seed);
        if (make_id && index == 0) {
            memcpy(dfuzz_col_names[index], "id", 3);
            dfuzz_fields[index].kind = ROWS_COLUMN_IDENTITY;
        }
        face_detail_fuzz_maybe_pair(0, index, seed);
        if (says == NULL && dfuzz_fields[index].kind == ROWS_COLUMN_WORDS) says = dfuzz_col_names[index];
    }
    *col_out = count;
    return says;
}

static const char *face_detail_fuzz_list_cols(const uint8_t *data, size_t size, uint32_t list_index, uint32_t *col_out) {
    uint16_t shape = (uint16_t)(2 + list_index);
    uint32_t start = *col_out;
    uint32_t count = 1 + (face_detail_fuzz_byte(data, size, 20 + list_index) % DFUZZ_INNER_COLS);
    bool make_id = (face_detail_fuzz_byte(data, size, 24 + list_index) & 1U) != 0;
    const char *link_name = NULL;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t slot = start + index;
        uint8_t seed = face_detail_fuzz_byte(data, size, 30 + list_index * DFUZZ_INNER_COLS + index);
        face_detail_fuzz_set_field(slot, shape, (uint8_t)(index + 1), seed);
        if (make_id && index == 0) {
            memcpy(dfuzz_col_names[slot], "id", 3);
            dfuzz_fields[slot].kind = ROWS_COLUMN_IDENTITY;
        }
        face_detail_fuzz_maybe_pair(start, slot, seed);
        if (link_name == NULL && dfuzz_fields[slot].kind == ROWS_COLUMN_LINK) link_name = dfuzz_col_names[slot];
    }
    *col_out = start + count;
    return link_name;
}

static void face_detail_fuzz_one_list(const uint8_t *data, size_t size, uint32_t list_index, uint32_t *col_out) {
    const char *link_name = face_detail_fuzz_list_cols(data, size, list_index, col_out);
    uint16_t shape = (uint16_t)(2 + list_index);
    face_detail_fuzz_token(dfuzz_list_names[list_index], 'l', list_index);
    face_detail_fuzz_token(dfuzz_list_titles[list_index], 't', list_index);
    dfuzz_lists[list_index] = (rows_list){.name = dfuzz_list_names[list_index], .shape = shape, .parent = DFUZZ_SHAPE};
    bool want_open = (face_detail_fuzz_byte(data, size, 50 + list_index) & 1U) != 0;
    dfuzz_specs[list_index] = (face_detail_list){
        .name = dfuzz_list_names[list_index],
        .title = core_str_from_cstr(dfuzz_list_titles[list_index]),
        .opens = want_open ? link_name : NULL,
    };
}

static bool face_detail_fuzz_list_has_open(uint16_t shape, uint32_t left_out) {
    for (uint32_t index = 0; index < dfuzz_table.column_count; index++) {
        const rows_field *field = &dfuzz_table.columns[index];
        if (field->shape != shape || field->rank != ROWS_RANK_ALWAYS) continue;
        if (!face_detail_fuzz_shown_kind(field->kind)) continue;
        bool closed = field->class == 0 || field->class >= 32 || ((left_out >> field->class) & 1U) != 0;
        if (!closed) return true;
    }
    return false;
}

static bool face_detail_fuzz_label_shared(const rows_field *target) {
    for (uint32_t index = 0; index < dfuzz_table.column_count; index++) {
        const rows_field *other = &dfuzz_table.columns[index];
        if (other != target && strcmp(other->label, target->label) == 0) return true;
    }
    return false;
}

static void face_detail_fuzz_check_headline(const char *doc) {
    if (dfuzz_ask.headline == NULL) return;
    const rows_field *head = rows_table_column(&dfuzz_table, DFUZZ_SHAPE, core_str_from_cstr(dfuzz_ask.headline));
    if (head == NULL) return;
    face_detail_fuzz_need(strstr(doc, head->name) == NULL);
    if (!face_detail_fuzz_label_shared(head)) face_detail_fuzz_need(strstr(doc, head->label) == NULL);
}

static void face_detail_fuzz_check_lists(const char *doc, uint32_t left_out) {
    for (uint32_t index = 0; index < dfuzz_ask.list_count; index++) {
        if (face_detail_fuzz_list_has_open(dfuzz_lists[index].shape, left_out)) continue;
        face_detail_fuzz_need(strstr(doc, dfuzz_list_names[index]) == NULL);
        face_detail_fuzz_need(strstr(doc, dfuzz_list_titles[index]) == NULL);
    }
}

static void face_detail_fuzz_check_hidden(const char *doc, uint32_t left_out) {
    face_detail_fuzz_need(strstr(doc, "not shown") == NULL);
    for (uint32_t index = 0; index < dfuzz_table.column_count; index++) {
        const rows_field *field = &dfuzz_table.columns[index];
        bool closed = field->class == 0 || field->class >= 32 || ((left_out >> field->class) & 1U) != 0;
        if (!closed) continue;
        if (strcmp(field->name, "id") != 0) face_detail_fuzz_need(strstr(doc, field->name) == NULL);
        face_detail_fuzz_need(strstr(doc, field->label) == NULL);
    }
    face_detail_fuzz_check_headline(doc);
    face_detail_fuzz_check_lists(doc, left_out);
}

static void face_detail_fuzz_check_doc(const char *says, core_str_t doc) {
    dfuzz_read = (screendoc_read){.name = "desk.item", .table = &dfuzz_table, .says = says};
    dfuzz_rules = (screendoc_rules){.reads = &dfuzz_read, .read_count = 1, .moves = true};
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = doc, .screen = dfuzz_ask.name, .rules = &dfuzz_rules, .arena = &arena};
    face_detail_fuzz_need(core_arena_init(&arena, dfuzz_arena, sizeof dfuzz_arena));
    face_detail_fuzz_need(core_buf_init(&reasons, dfuzz_reasons, sizeof dfuzz_reasons));
    face_detail_fuzz_need(screendoc_check(&dfuzz_parsed, &input, &reasons));
    face_detail_fuzz_need(dfuzz_parsed.part_count <= FACE_DETAIL_PARTS_MAX);
}

static void face_detail_fuzz_prepare(const uint8_t *data, size_t size, uint32_t list_count) {
    uint32_t left_out = (uint32_t)face_detail_fuzz_byte(data, size, 60) | ((uint32_t)face_detail_fuzz_byte(data, size, 61) << 8U);
    uint8_t head_pick = face_detail_fuzz_byte(data, size, 62);
    const char *headline = NULL;
    if ((head_pick & 1U) != 0 && dfuzz_table.column_count > 0) {
        uint32_t slot = (head_pick >> 1U) % dfuzz_table.column_count;
        if (dfuzz_fields[slot].shape == DFUZZ_SHAPE) headline = dfuzz_fields[slot].name;
    }
    dfuzz_ask = (face_detail_ask){
        .table = &dfuzz_table,
        .name = core_str_from_cstr("item"),
        .read = core_str_from_cstr("desk.item"),
        .title = core_str_from_cstr("Item"),
        .icon = core_str_from_cstr("info"),
        .headline = headline,
        .lists = list_count > 0 ? dfuzz_specs : NULL,
        .list_count = list_count,
        .classes_left_out = left_out,
    };
}

static void face_detail_fuzz_run(const char *says) {
    core_buf_t out;
    face_detail_fuzz_need(core_buf_init(&out, dfuzz_doc, sizeof dfuzz_doc));
    face_list_fault planned = face_detail_planned(&dfuzz_ask, &dfuzz_plan);
    face_list_fault written = face_detail_write(&dfuzz_ask, &out);
    face_detail_fuzz_need(planned == written);
    if (written == FACE_LIST_MADE) {
        face_detail_fuzz_need(dfuzz_plan.count <= FACE_DETAIL_FACTS_MAX);
        face_detail_fuzz_check_hidden(core_buf_cstr(&out), dfuzz_ask.classes_left_out);
        if (says != NULL) face_detail_fuzz_check_doc(says, core_buf_str(&out));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t col_count = 0;
    const char *says = face_detail_fuzz_outer(data, size, &col_count);
    uint32_t list_count = face_detail_fuzz_byte(data, size, 58) % (DFUZZ_LISTS + 1);
    for (uint32_t index = 0; index < list_count; index++) face_detail_fuzz_one_list(data, size, index, &col_count);
    dfuzz_table = (rows_table){
        .columns = dfuzz_fields, .lists = list_count > 0 ? dfuzz_lists : NULL,
        .shape = DFUZZ_SHAPE, .column_count = (uint16_t)col_count, .list_count = (uint16_t)list_count};
    face_detail_fuzz_prepare(data, size, list_count);
    face_detail_fuzz_run(says);
    return 0;
}

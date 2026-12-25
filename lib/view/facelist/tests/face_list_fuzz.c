#include <stdlib.h>
#include <string.h>

#include "lib/view/facelist/face_list.h"
#include "lib/view/screendoc/screendoc.h"

enum {
    FUZZ_COLS_MAX = 12,
    FUZZ_COL_BYTES = 8,
    FUZZ_DOC_BYTES = 16384,
    FUZZ_ARENA_BYTES = 524288,
    FUZZ_SHAPE = 1,
    FUZZ_KINDS = 11,
    FUZZ_CLASSES = 9,
    FUZZ_RANKS = 3
};

static char fuzz_names[FUZZ_COLS_MAX][FUZZ_COL_BYTES];
static char fuzz_labels[FUZZ_COLS_MAX][FUZZ_COL_BYTES];
static rows_field fuzz_fields[FUZZ_COLS_MAX];
static char fuzz_doc[FUZZ_DOC_BYTES];
static char fuzz_reasons[SCREENDOC_REASONS_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_arena[FUZZ_ARENA_BYTES];
static screendoc fuzz_parsed;
static rows_table fuzz_table;
static face_list_ask fuzz_ask;
static face_list_plan fuzz_plan;
static screendoc_read fuzz_read;
static screendoc_rules fuzz_rules;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void face_list_fuzz_need(bool holds) {
    if (!holds) abort();
}

static uint8_t face_list_fuzz_byte(const uint8_t *data, size_t size, size_t place) {
    return size > 0 ? data[place % size] : 0;
}

static void face_list_fuzz_name(char out[FUZZ_COL_BYTES], uint8_t index, bool is_id) {
    if (is_id) {
        memcpy(out, "id", 3);
        return;
    }
    out[0] = 'c';
    out[1] = (char)('a' + (index % 26));
    out[2] = 'x';
    out[3] = '\0';
}

static const char *face_list_fuzz_build(const uint8_t *data, size_t size, rows_table *table, const char **link_name) {
    uint32_t count = 1 + (face_list_fuzz_byte(data, size, 0) % FUZZ_COLS_MAX);
    const char *says = NULL;
    *link_name = NULL;
    for (uint32_t index = 0; index < count; index++) {
        uint8_t kind = (uint8_t)(1 + (face_list_fuzz_byte(data, size, 1 + index * 3) % FUZZ_KINDS));
        uint8_t rank = (uint8_t)(1 + (face_list_fuzz_byte(data, size, 2 + index * 3) % FUZZ_RANKS));
        uint8_t class_num = (uint8_t)(1 + (face_list_fuzz_byte(data, size, 3 + index * 3) % FUZZ_CLASSES));
        bool make_id = index == 0 && (face_list_fuzz_byte(data, size, 40) & 1U) != 0;
        if (make_id) kind = ROWS_COLUMN_IDENTITY;
        if (index == 1 && says == NULL) kind = ROWS_COLUMN_WORDS;
        face_list_fuzz_name(fuzz_names[index], (uint8_t)index, make_id);
        face_list_fuzz_name(fuzz_labels[index], (uint8_t)index, false);
        fuzz_fields[index] = (rows_field){
            .name = fuzz_names[index],
            .label = fuzz_labels[index],
            .shape = FUZZ_SHAPE,
            .key = (uint8_t)(index + 1),
            .kind = kind,
            .rank = rank,
            .class = class_num,
        };
        if (says == NULL && kind == ROWS_COLUMN_WORDS) says = fuzz_names[index];
        if (*link_name == NULL && kind == ROWS_COLUMN_LINK) *link_name = fuzz_names[index];
    }
    *table = (rows_table){.columns = fuzz_fields, .shape = FUZZ_SHAPE, .column_count = (uint16_t)count};
    return says;
}

static uint32_t face_list_fuzz_step(uint32_t room) {
    if (room >= 1200U) return 1200U;
    if (room >= 960U) return 960U;
    if (room >= 768U) return 768U;
    if (room >= 600U) return 600U;
    return room;
}

static void face_list_fuzz_check_plan(const face_list_ask *ask, const face_list_plan *plan) {
    face_list_fuzz_need(plan->count >= 1 && plan->count <= FACE_LIST_COLUMNS_MAX);
    uint32_t sum = 0;
    for (uint32_t index = 0; index < plan->count; index++) {
        face_list_fuzz_need(plan->columns[index].weight >= 1 && plan->columns[index].weight <= 9);
        face_list_fuzz_need(plan->columns[index].field->rank != ROWS_RANK_THING);
        sum += plan->columns[index].pixels;
    }
    uint32_t children = plan->count + (ask->opens != NULL ? 1U : 0U);
    uint32_t gaps = children > 1U ? (children - 1U) * FACE_LIST_GAP : 0U;
    uint32_t inset = ask->opens != NULL ? 32U : 0U;
    if (plan->wide) {
        face_list_fuzz_need(sum + gaps + inset <= face_list_fuzz_step(ask->room) - FACE_LIST_SPARE - FACE_LIST_BAR);
    } else {
        face_list_fuzz_need(sum == 0);
    }
}

static void face_list_fuzz_check_doc(const char *says, core_str_t doc) {
    fuzz_read = (screendoc_read){.name = "desk.items", .table = &fuzz_table, .says = says};
    fuzz_rules = (screendoc_rules){.reads = &fuzz_read, .read_count = 1, .moves = true};
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = doc, .screen = fuzz_ask.name, .rules = &fuzz_rules, .arena = &arena};
    face_list_fuzz_need(core_arena_init(&arena, fuzz_arena, sizeof fuzz_arena));
    face_list_fuzz_need(core_buf_init(&reasons, fuzz_reasons, sizeof fuzz_reasons));
    face_list_fuzz_need(screendoc_check(&fuzz_parsed, &input, &reasons));
    face_list_fuzz_need(fuzz_parsed.part_count <= FACE_LIST_PARTS_MAX);
}

static void face_list_fuzz_prepare(const uint8_t *data, size_t size, const char *link_name) {
    uint32_t low = face_list_fuzz_byte(data, size, 41);
    uint32_t high = face_list_fuzz_byte(data, size, 42);
    uint32_t room = 180 + ((low | (high << 8U)) % 1400);
    uint32_t rows = face_list_fuzz_byte(data, size, 43) % 45;
    uint32_t left_out = (uint32_t)face_list_fuzz_byte(data, size, 44) | ((uint32_t)face_list_fuzz_byte(data, size, 45) << 8U);
    bool use_link = (face_list_fuzz_byte(data, size, 46) & 1U) != 0;
    fuzz_ask = (face_list_ask){
        .table = &fuzz_table,
        .name = core_str_from_cstr("items"),
        .read = core_str_from_cstr("desk.items"),
        .title = core_str_from_cstr("Items"),
        .icon = core_str_from_cstr("info"),
        .opens = use_link ? link_name : NULL,
        .room = room,
        .rows = rows,
        .classes_left_out = left_out,
    };
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *link_name = NULL;
    const char *says = face_list_fuzz_build(data, size, &fuzz_table, &link_name);
    core_buf_t out;
    face_list_fuzz_prepare(data, size, link_name);
    face_list_fuzz_need(core_buf_init(&out, fuzz_doc, sizeof fuzz_doc));
    face_list_fault planned = face_list_planned(&fuzz_ask, &fuzz_plan);
    face_list_fault written = face_list_write(&fuzz_ask, &out);
    face_list_fuzz_need(planned == written);
    if (written == FACE_LIST_MADE) {
        face_list_fuzz_check_plan(&fuzz_ask, &fuzz_plan);
        if (says != NULL) face_list_fuzz_check_doc(says, core_buf_str(&out));
    }
    return 0;
}

#include "lib/fmt/jw/jw.h"
#include "lib/view/pagelook/src/pagelook_internal.h"

enum { READ_CLOSING_BYTES = 2 };

typedef struct pagelook_list {
    rows_data data;
    size_t used;
    uint32_t rows;
    uint32_t most;
    bool cut;
    bool broken;
    uint8_t reserved[6];
} pagelook_list;

static uint32_t read_wanted(const screendoc_source *source) {
    int64_t wanted = SCREENDOC_ROWS_MAX;
    (void)json_get_i64(json_obj_get(source->value, core_str_from_cstr("rows")), &wanted);
    for (uint32_t rows = 1; rows < SCREENDOC_ROWS_MAX; rows++) {
        if (wanted == rows) return rows;
    }
    return SCREENDOC_ROWS_MAX;
}

static bool read_row(pagelook *look, pagelook_list *list, rows_place place) {
    core_buf_t row;
    json_writer_t writer;
    rows_words words = {.place = look->masked, .capacity = sizeof look->masked, .shown = pagelook_plain, .context = look,
                        .broken = core_str_from_cstr("(not readable)")};
    size_t start = list->used + (list->rows > 0 ? 1 : 0);
    if (start + READ_CLOSING_BYTES >= sizeof look->lines) return false;
    if (!core_buf_init(&row, look->lines + start, sizeof look->lines - READ_CLOSING_BYTES - start)) return false;
    (void)json_w_init(&writer, &row);
    bool written = rows_data_write(&list->data, place, &words, &writer);
    if (!written && !core_buf_overflow(&row)) list->broken = true;
    if (!written) return false;
    if (list->rows > 0) look->lines[start - 1] = ',';
    list->used = start + core_buf_len(&row);
    list->rows++;
    return true;
}

static void read_rows(pagelook *look, pagelook_list *list) {
    rows_place place = {0};
    rows_place whole = {.start = 0, .end = list->data.bytes};
    look->lines[0] = '[';
    list->used = 1;
    list->cut = rows_data_rest(&list->data, whole, list->data.table->shape) > 0;
    while (rows_data_next(&list->data, &place)) {
        if (list->rows == list->most || !read_row(look, list, place)) {
            list->cut = true;
            break;
        }
    }
    look->lines[list->used] = ']';
    list->used++;
}

static void read_take(pagelook *look, pagelook_list *list, screenframe_source *shown) {
    size_t mark = core_arena_mark(&look->arena);
    json_limits_t limits = json_limits_default();
    limits.max_elements = PAGELOOK_VALUES_MAX;
    read_rows(look, list);
    if (list->broken || (list->rows == 0 && list->cut)) return;
    if (json_parse(&look->arena, (core_str_t){look->lines, list->used}, &limits, &shown->rows, NULL) != JSON_OK) {
        (void)core_arena_reset_to(&look->arena, mark);
        shown->rows = NULL;
        return;
    }
    shown->state = list->rows > 0 ? SCREENFRAME_ROWS : SCREENFRAME_NONE;
    shown->cut = list->cut && shown->many.len > 0;
}

void pagelook_read_next(pagelook *look) {
    const screendoc_source *source = &look->doc->sources[look->next];
    screenframe_source *shown = &look->sources[look->next];
    uint32_t wanted = read_wanted(source);
    pagelook_list list = {.most = shown->many.len > 0 ? SCREENDOC_ROWS_MAX : wanted};
    pagelook_source asked = {.read = source->read, .arguments = json_obj_get(source->value, core_str_from_cstr("args")),
                             .name = source->name, .rows = list.most};
    pagelook_answer answer = {.place = look->answer, .capacity = sizeof look->answer};
    look->next++;
    pagelook_state state = look->asks.read(look->asks.context, &look->ask, &asked, &answer);
    if (state == PAGELOOK_DENIED) shown->state = SCREENFRAME_DENIED;
    if (state != PAGELOOK_READ || answer.bytes > sizeof look->answer) return;
    if (rows_data_open(&list.data, look->answer, answer.bytes, source->read->table)) read_take(look, &list, shown);
}

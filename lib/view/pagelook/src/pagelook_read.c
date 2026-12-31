#include "lib/base/core/narrow.h"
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

uint32_t pagelook_wanted(const screendoc_source *source) {
    int64_t wanted = 0;
    if (!json_get_i64(json_obj_get(source->value, core_str_from_cstr("rows")), &wanted)) return SCREENDOC_ROWS_MAX;
    for (uint32_t rows = 1; rows < SCREENDOC_ROWS_MAX; rows++) {
        if (wanted == rows) return rows;
    }
    return SCREENDOC_ROWS_MAX;
}

static core_str_t read_told(void *context, uint8_t kind, int64_t value) {
    pagelook *look = context;
    return face_words_told(&look->told, kind, value);
}

static bool read_row(pagelook *look, pagelook_list *list, rows_place place) {
    core_buf_t row;
    json_writer_t writer;
    rows_words words = {.place = look->masked, .capacity = sizeof look->masked, .shown = pagelook_plain, .told = read_told, .context = look,
                        .broken = core_str_from_cstr("(not readable)")};
    size_t start = list->used + (list->rows > 0 ? 1 : 0);
    if (start + READ_CLOSING_BYTES >= sizeof look->lines) return false;
    if (!core_buf_init(&row, look->lines + start, sizeof look->lines - READ_CLOSING_BYTES - start)) return false;
    bool written = json_w_init(&writer, &row) && rows_data_write(&list->data, place, &words, &writer);
    if (!written && !core_buf_overflow(&row)) list->broken = true;
    if (!written) return false;
    if (list->rows > 0) look->lines[start - 1] = ',';
    list->used = start + core_buf_len(&row);
    if (!core_narrow_u32(list->used, &look->ends[list->rows])) return false;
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
}

static json_err_t read_parse(pagelook *look, const pagelook_list *list, const json_value_t **rows, size_t *place) {
    json_limits_t limits = json_limits_default();
    limits.max_elements = PAGELOOK_VALUES_MAX;
    look->lines[list->used] = ']';
    return json_parse(&look->arena, (core_str_t){look->lines, list->used + 1}, &limits, (json_output_t){rows, place});
}

static void read_shorten(const pagelook *look, pagelook_list *list, size_t place) {
    while (list->rows > 0 && look->ends[list->rows - 1] > place) list->rows--;
    list->used = list->rows > 0 ? look->ends[list->rows - 1] : 1;
    list->cut = true;
}

static void read_take(pagelook *look, pagelook_list *list, screenframe_source *shown) {
    const json_value_t *rows = NULL;
    size_t place = 0;
    read_rows(look, list);
    if (list->broken) return;
    json_err_t error = read_parse(look, list, &rows, &place);
    if (error == JSON_E_LIMIT) {
        read_shorten(look, list, place);
        error = read_parse(look, list, &rows, &place);
    }
    if (error != JSON_OK || (list->rows == 0 && list->cut)) return;
    shown->rows = rows;
    shown->state = list->rows > 0 ? SCREENFRAME_ROWS : SCREENFRAME_NONE;
    shown->cut = list->cut && shown->many.len > 0;
}

void pagelook_read_next(pagelook *look) {
    const screendoc_source *source = &look->doc->sources[look->next];
    screenframe_source *shown = &look->sources[look->next];
    const rows_table *shows = &look->tables[look->next];
    pagelook_list list = {.most = shown->many.len > 0 ? SCREENDOC_ROWS_MAX : 1};
    pagelook_source asked = {.read = source->read, .arguments = json_obj_get(source->value, core_str_from_cstr("args")),
                             .name = source->name, .rows = list.most};
    pagelook_answer answer = {.place = look->answer, .capacity = sizeof look->answer};
    if (core_str_eq(source->name, look->ask.after_source)) asked.after = look->ask.after;
    look->next++;
    pagelook_state state = look->asks.ops->read(look->asks.context, &look->ask, &asked, &answer);
    if (state == PAGELOOK_DENIED) shown->state = SCREENFRAME_DENIED;
    if (state != PAGELOOK_READ || answer.bytes > sizeof look->answer) return;
    if (!rows_data_open(&list.data, look->answer, answer.bytes, source->read->table)) return;
    list.data.table = shows;
    shown->before = asked.after.len > 0 ? answer.before : 0;
    shown->gone = asked.after.len > 0 && answer.gone;
    read_take(look, &list, shown);
}

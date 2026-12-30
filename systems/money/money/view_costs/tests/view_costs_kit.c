#include "systems/money/money/view_costs/tests/view_costs_kit.h"

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"

enum { SHEET_JSON_BYTES = 32768, SHEET_WORDS_BYTES = 256, SHEET_OFFSET_S = 7200 };

static view_costs_scratch sheet_scratch;
static unsigned char sheet_reply[ROWS_TAIL_MAX];
static char sheet_json[SHEET_JSON_BYTES];

static core_str_t sheet_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *row_written(const rows_data *data, rows_place row) {
    static char place[SHEET_WORDS_BYTES];
    static face_words told = {.base_offset_s = SHEET_OFFSET_S};
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = sheet_shown, .context = &told,
                              .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    core_buf_t out;
    json_writer_t writer;
    if (!core_buf_init(&out, sheet_json, sizeof sheet_json - 1) || !json_w_init(&writer, &out)) return "no room";
    if (!rows_data_write(data, row, &words, &writer) || !json_w_done(&writer)) return "not written";
    sheet_json[core_buf_str(&out).len] = '\0';
    return sheet_json;
}

const char *sheet_written(int32_t day) {
    view_costs_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                                  .scratch = &sheet_scratch, .night = day};
    uint32_t bytes = 0;
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    if (!view_costs_sheet_night_collect(&read, sheet_reply, sizeof sheet_reply, &bytes)) return "refused";
    if (!rows_data_open(&data, sheet_reply, bytes, &view_costs_sheet_night_table)) return "not open";
    if (rows_data_unnamed(&data, &loose) || rows_data_idless(&data, &loose) || !rows_data_next(&data, &row)) return "no row";
    return row_written(&data, row);
}

bool sheet_known(void) {
    view_costs_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                                  .scratch = &sheet_scratch, .night = KIT_DAY};
    return view_costs_sheet_known(&read);
}

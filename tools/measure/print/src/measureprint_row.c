#include "tools/measure/print/src/measureprint_row.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ROW_FIRST_SIGN = 0x20, ROW_LAST_SIGN = 0x7E, ROW_BYTE_BITS = 8, PART_ENDING_BYTES = 6 };

typedef struct row_hidden {
    const ev_entry *entry;
    const char *field;
} row_hidden;

static const row_hidden hidden[] = {
    {&measure_source_entry, "machine"},
    {&measure_source_entry, "starts"},
    {&measure_source_entry, "label_bytes"},
    {&measure_machine_entry, "known"},
};

static const char row_head[] = "start\twriter\tnumber\ttime_us\tmachine\tprogram\tversion";
static const char hex_digits[] = "0123456789abcdef";

static bool is_shown(const ev_entry *entry, const ev_field *field) {
    if (field->role == EV_RESERVED || field->role == EV_TAIL_COUNT || field->count != 1) return false;
    for (size_t index = 0; index < sizeof hidden / sizeof hidden[0]; index++) {
        if (hidden[index].entry == entry && strcmp(hidden[index].field, field->name) == 0) return false;
    }
    return true;
}

static void put_hex(core_buf_t *line, unsigned char byte) {
    core_buf_put_char(line, hex_digits[byte >> 4]);
    core_buf_put_char(line, hex_digits[byte & 15]);
}

static void put_text(core_buf_t *line, const unsigned char *text, size_t length) {
    for (size_t index = 0; index < length; index++) {
        bool plain = text[index] >= ROW_FIRST_SIGN && text[index] <= ROW_LAST_SIGN;
        if (text[index] == '\\') {
            core_buf_put(line, "\\\\", 2);
        } else if (plain) {
            core_buf_put(line, &text[index], 1);
        } else {
            core_buf_put(line, "\\x", 2);
            put_hex(line, text[index]);
        }
    }
}

static void put_signed(core_buf_t *line, int64_t value) {
    if (value < 0) core_buf_put_char(line, '-');
    core_buf_put_u64(line, value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value);
}

static uint32_t width_of(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

static uint64_t load(const unsigned char *place, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) value |= (uint64_t)place[index] << (ROW_BYTE_BITS * index);
    return value;
}

static void put_value(core_buf_t *line, const ev_field *field, const unsigned char *payload) {
    int64_t value = 0;
    if (field->scalar != EV_I64) {
        core_buf_put_u64(line, load(payload + field->offset, width_of(field->scalar)));
        return;
    }
    memcpy(&value, payload + field->offset, sizeof value);
    put_signed(line, value);
}

static bool send_line(measureprint *print) {
    core_buf_put_char(&print->line, '\n');
    if (core_buf_overflow(&print->line)) return false;
    return print->ask->write(print->ask->context, core_buf_cstr(&print->line), core_buf_len(&print->line));
}

static void put_field_name(core_buf_t *line, const ev_field *field) {
    size_t length = strlen(field->name);
    if (field->role == EV_TAIL_PART) length -= PART_ENDING_BYTES;
    core_buf_put_char(line, '\t');
    core_buf_put(line, field->name, length);
}

static void put_figure_names(measureprint *print) {
    core_buf_t names;
    core_str_t name;
    core_str_t rest;
    (void)core_buf_init(&names, print->figures, sizeof print->figures);
    (void)hwline_write_header(&names);
    rest = core_buf_str(&names);
    for (uint32_t place = 0; place < HWLINE_HEAD_COLUMNS + HWLINE_VALUES; place++) {
        (void)core_str_split_once(rest, core_str_from_cstr(","), &name, &rest);
        if (place < HWLINE_HEAD_COLUMNS) continue;
        core_buf_put_char(&print->line, '\t');
        core_buf_put_str(&print->line, name);
    }
}

bool measureprint_names(measureprint *print) {
    const ev_entry *entry = print->entry;
    (void)core_buf_init(&print->line, print->text, sizeof print->text);
    core_buf_put_str(&print->line, core_str_from_cstr(row_head));
    for (uint32_t index = 0; index < entry->field_count; index++) {
        if (is_shown(entry, &entry->fields[index])) put_field_name(&print->line, &entry->fields[index]);
    }
    if (entry == &measure_machine_entry) put_figure_names(print);
    return send_line(print);
}

static void put_version(core_buf_t *line, const uint8_t *version) {
    bool known = false;
    for (uint32_t index = 0; index < MEASURE_VERSION_BYTES; index++) known = known || version[index] != 0;
    for (uint32_t index = 0; known && index < MEASURE_VERSION_BYTES; index++) put_hex(line, version[index]);
}

static void put_head(core_buf_t *line, const measureprint_source *source, const rawfile_record *record) {
    core_buf_put_u64(line, source->told.starts);
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, record->system);
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, record->head.seq);
    core_buf_put_char(line, '\t');
    if (ev_time_known(&record->head)) put_signed(line, record->head.time_us);
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, source->told.machine);
    core_buf_put_char(line, '\t');
    put_text(line, (const unsigned char *)source->label, source->told.label_bytes);
    core_buf_put_char(line, '\t');
    put_version(line, source->told.version);
}

static void put_fields(core_buf_t *line, const ev_entry *entry, const unsigned char *payload) {
    const unsigned char *tail = payload + entry->fixed_bytes;
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint32_t length = field->role == EV_TAIL_PART ? payload[field->offset] : 0;
        bool shown = is_shown(entry, field);
        if (shown) core_buf_put_char(line, '\t');
        if (shown && field->role == EV_TAIL_PART) put_text(line, tail, length);
        if (shown && field->role != EV_TAIL_PART) put_value(line, field, payload);
        tail += length;
    }
}

static void put_figures(core_buf_t *line, const unsigned char *payload) {
    const unsigned char *figure = payload + sizeof(measure_machine);
    uint64_t known = load(payload + offsetof(measure_machine, known), sizeof known);
    for (uint32_t column = 0; column < MEASURE_FIGURES_MOST; column++) {
        core_buf_put_char(line, '\t');
        if ((known >> column & 1) == 0) continue;
        core_buf_put_u64(line, load(figure, sizeof(measure_figure)));
        figure += sizeof(measure_figure);
    }
}

bool measureprint_row(measureprint *print, const measureprint_source *source, const rawfile_record *record) {
    (void)core_buf_init(&print->line, print->text, sizeof print->text);
    put_head(&print->line, source, record);
    put_fields(&print->line, print->entry, record->payload);
    if (print->entry == &measure_machine_entry) put_figures(&print->line, record->payload);
    return send_line(print);
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/measure/print/tests/measureprint_kit.h"

enum {
    FUZZ_STEPS = 48,
    FUZZ_PAYLOAD = 512,
    FUZZ_RAW_MAX = 65536,
    FUZZ_OUT_BYTES = 524288,
    FUZZ_FIRST_SIGN = 0x20,
    FUZZ_LAST_SIGN = 0x7E,
    FUZZ_PREFIX = 8,
    FUZZ_SOURCES = 4,
    FUZZ_WILD_SHARE = 32
};

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t cursor;
    uint64_t number;
    uint32_t told;
    uint32_t wanted;
} fuzz_input;

static unsigned char fuzz_payload[FUZZ_PAYLOAD];
static char fuzz_first[FUZZ_OUT_BYTES];
static char fuzz_full[FUZZ_OUT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool fuzz_byte_ok(unsigned char byte) {
    return (byte >= FUZZ_FIRST_SIGN && byte <= FUZZ_LAST_SIGN) || byte == '\t' || byte == '\n';
}

static void fuzz_check_shape(const char *text) {
    size_t length = strlen(text);
    uint32_t header_tabs = 0;
    uint32_t line_tabs = 0;
    bool in_header = true;
    if (length == 0u) return;
    fuzz_require(text[length - 1u] == '\n');
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)text[index];
        fuzz_require(fuzz_byte_ok(byte));
        if (byte == '\t') {
            header_tabs += in_header ? 1u : 0u;
            line_tabs += in_header ? 0u : 1u;
        }
        if (byte == '\n') {
            fuzz_require(in_header || line_tabs == header_tabs);
            in_header = false;
            line_tabs = 0;
        }
    }
}

static uint8_t fuzz_byte(fuzz_input *input) {
    return input->cursor < input->size ? input->data[input->cursor++] : 0u;
}

static uint64_t fuzz_value(fuzz_input *input, uint32_t width) {
    uint32_t taken = width == 1u ? 1u : fuzz_byte(input) % (width + 1u);
    uint64_t value = 0;
    for (uint32_t index = 0; index < taken; index++) value = value << 8 | fuzz_byte(input);
    return value;
}

static uint64_t fuzz_bounded(const ev_field *field, uint64_t value) {
    uint64_t low = (uint64_t)field->low;
    return field->bounded ? low + value % ((uint64_t)field->high - low + 1u) : value;
}

static void fuzz_field(fuzz_input *input, const ev_field *field) {
    static const uint32_t widths[] = {[EV_U8] = 1, [EV_U16] = 2, [EV_U32] = 4, [EV_U64] = 8, [EV_I64] = 8};
    uint32_t width = widths[field->scalar];
    if (field->role == EV_RESERVED) return;
    for (uint32_t index = 0; index < field->count; index++) {
        uint64_t value = fuzz_bounded(field, fuzz_value(input, width));
        memcpy(fuzz_payload + field->offset + (size_t)index * width, &value, width);
    }
}

static uint32_t fuzz_texts(fuzz_input *input, const ev_entry *entry) {
    uint32_t length = 0;
    for (uint32_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->role == EV_TAIL_PART) length += fuzz_payload[field->offset];
    }
    for (uint32_t index = 0; index < length; index++) fuzz_payload[entry->fixed_bytes + index] = fuzz_byte(input);
    return length;
}

static uint32_t fuzz_figures(fuzz_input *input) {
    measure_machine machine;
    uint32_t length = 0;
    memcpy(&machine, fuzz_payload, sizeof machine);
    machine.count = 0;
    for (uint64_t left = machine.known; left != 0u; left &= left - 1u) {
        uint64_t figure = fuzz_bounded(measure_machine_entry.tail_fields, fuzz_value(input, sizeof figure));
        memcpy(fuzz_payload + sizeof machine + length, &figure, sizeof figure);
        length += (uint32_t)sizeof figure;
        machine.count++;
    }
    memcpy(fuzz_payload, &machine, sizeof machine);
    return length;
}

static uint32_t fuzz_source(fuzz_input *input, bool tells) {
    uint32_t most = tells && input->told < FUZZ_SOURCES ? input->told + 1u : input->told;
    uint8_t byte = fuzz_byte(input);
    uint32_t source = 1u + byte % most;
    if (tells && source > input->told) input->told = source;
    if (!tells && byte == UINT8_MAX) source = FUZZ_SOURCES + 1u;
    return source;
}

static uint16_t fuzz_system(fuzz_input *input, const ev_entry *entry) {
    bool own = entry == &measure_closed_entry || (entry == &measure_lost_entry && fuzz_byte(input) % 2u == 1u);
    return own ? MEASUREFILE_OWN : MEASUREFILE_SAID;
}

static void fuzz_sound(fuzz_input *input, uint32_t place) {
    const ev_entry *entry = measure_library.entries[place];
    uint32_t source = fuzz_source(input, entry == &measure_source_entry);
    uint16_t system = fuzz_system(input, entry);
    uint32_t length = entry->fixed_bytes;
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    for (uint32_t index = 0; index < entry->field_count; index++) fuzz_field(input, &entry->fields[index]);
    memcpy(fuzz_payload, &source, sizeof source);
    length += entry == &measure_machine_entry ? fuzz_figures(input) : fuzz_texts(input, entry);
    measureprint_kit_put(system, (uint16_t)(MEASUREFILE_FIRST_KIND + place), input->number++, (ev_bytes){fuzz_payload, length, 0});
}

static void fuzz_wild(fuzz_input *input) {
    uint16_t system = (uint16_t)(1u + fuzz_byte(input) % 3u);
    uint16_t kind = (uint16_t)(MEASUREFILE_FIRST_KIND + fuzz_byte(input) % 13u);
    uint32_t length = fuzz_byte(input);
    for (uint32_t index = 0; index < length; index++) fuzz_payload[index] = fuzz_byte(input);
    measureprint_kit_put(system, kind, input->number++, (ev_bytes){fuzz_payload, length, 0});
}

static void fuzz_record(fuzz_input *input) {
    uint32_t form = fuzz_byte(input);
    uint32_t place = fuzz_byte(input) % measure_library.entry_count;
    if (form % FUZZ_WILD_SHARE == FUZZ_WILD_SHARE - 1u) {
        fuzz_wild(input);
    } else {
        fuzz_sound(input, form % 2u == 0u ? input->wanted : place);
    }
}

static void fuzz_time(fuzz_input *input) {
    uint8_t byte = fuzz_byte(input);
    measureprint_kit_time(byte == 0u ? INT64_MIN : (int64_t)byte - 10);
}

static void fuzz_step(fuzz_input *input) {
    uint32_t action = fuzz_byte(input) % 8u;
    if (action == 0u) measureprint_kit_commit();
    if (action == 1u) fuzz_time(input);
    if (action == 2u || action == 3u) fuzz_sound(input, 0);
    if (action >= 4u) fuzz_record(input);
}

static void fuzz_check_cut(const char *kind, uint64_t after, uint64_t cut_at) {
    measureprint_rc cut_rc;
    measureprint_kit_cut(cut_at);
    cut_rc = measureprint_kit_run(kind, after);
    fuzz_check_shape(measureprint_kit_text());
    if (cut_at < RAWFILE_HEADER_BYTES) fuzz_require(cut_rc == MEASUREPRINT_E_FILE);
    if (cut_rc == MEASUREPRINT_GOOD) {
        size_t cut_len = strlen(measureprint_kit_text());
        fuzz_require(strncmp(measureprint_kit_text(), fuzz_full, cut_len) == 0);
    }
}

static void fuzz_script(const uint8_t *data, size_t size, const char *kind, uint64_t after) {
    fuzz_input input = {.data = data, .size = size, .cursor = 2, .number = 2, .told = 1, .wanted = data[0] % measure_library.entry_count};
    uint64_t total;
    measureprint_rc full_rc;
    measureprint_kit_begin();
    measureprint_kit_source(1, 1, core_str_from_cstr("a"));
    for (uint32_t step = 0; step < FUZZ_STEPS && input.cursor < size; step++) fuzz_step(&input);
    measureprint_kit_commit();
    total = measureprint_kit_size();
    full_rc = measureprint_kit_run(kind, after);
    fuzz_check_shape(measureprint_kit_text());
    strcpy(fuzz_full, measureprint_kit_text());
    fuzz_require(measureprint_kit_run(kind, after) == full_rc);
    fuzz_require(strcmp(fuzz_full, measureprint_kit_text()) == 0);
    if (full_rc == MEASUREPRINT_GOOD && total > 0u) fuzz_check_cut(kind, after, (uint64_t)data[1] * total / 256u);
}

static void fuzz_raw(const uint8_t *data, size_t size, const char *kind, uint64_t after) {
    ports_kfs_t port;
    measureprint_rc result;
    if (size > FUZZ_RAW_MAX) return;
    measureprint_kit_begin();
    measureprint_kit_commit();
    port = measureprint_kit_folder();
    fuzz_require(port.ops->replace(port.ctx, core_str_from_cstr("m.raw"), (ports_bytes_t){data, size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK);
    result = measureprint_kit_run(kind, after);
    fuzz_check_shape(measureprint_kit_text());
    strcpy(fuzz_first, measureprint_kit_text());
    fuzz_require(measureprint_kit_run(kind, after) == result);
    fuzz_require(strcmp(fuzz_first, measureprint_kit_text()) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *kind;
    uint64_t after;
    if (size < 2u) return 0;
    kind = measure_library.entries[data[0] % measure_library.entry_count]->name + FUZZ_PREFIX;
    after = data[1] % 5u;
    if ((data[0] & 7u) == 0u) {
        fuzz_raw(data + 2u, size - 2u, kind, after);
    } else {
        fuzz_script(data, size, kind, after);
    }
    return 0;
}

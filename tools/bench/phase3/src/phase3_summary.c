#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/declare/declare.h"
#include "tools/bench/phase3/phase3_summary.h"

enum { LINES_MAX = 2048, LABEL_BYTES = 160, SHOWN_BYTES = 8, STEP_BYTES = 3 * sizeof(uint16_t), LINK_BYTES = 2 * SHA256_BYTES + 12 + STEP_BYTES };

typedef struct line {
    char label[LABEL_BYTES];
    uint64_t records;
    uint8_t sum[SHA256_BYTES];
} line;

static line lines[LINES_MAX];
static size_t line_count;
static uint16_t before[3];
static uint16_t latest[3];
static _Alignas(8) unsigned char masked[EV_MAX_PAYLOAD_BYTES];
static rawfile_record current;
static rawfile_record origin;
static char label_room[LABEL_BYTES];
static evplan plan;
static evwire_report wiring;
static _Alignas(8) evplan_kind plan_kinds[CLUB_PLAN_KINDS];
static _Alignas(8) evplan_ref plan_refs[CLUB_PLAN_REFS];
static _Alignas(8) evplan_instance plan_instances[CLUB_PLAN_INSTANCES];

static bool build_plan(void) {
    evplan_args args = {.application = &club_application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = plan_kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = plan_refs, .ref_cap = CLUB_PLAN_REFS,
                                   .instances = plan_instances, .instance_cap = CLUB_PLAN_INSTANCES}};
    return evplan_build(&plan, &args, &wiring) == EVPLAN_OK;
}

static const char *entry_name(const rawfile_record *record) {
    const evplan_kind *known = evplan_kind_of(&plan, (uint16_t)(record->system - 1u), record->head.kind);
    return known == NULL || known->entry == NULL ? NULL : known->entry->name;
}

static bool chain(uint8_t sum[SHA256_BYTES], const void *bytes, size_t length, int64_t time_us) {
    uint8_t link[LINK_BYTES];
    uint32_t size = (uint32_t)length;
    memcpy(link, sum, SHA256_BYTES);
    if (!sha256_of(bytes, length, link + SHA256_BYTES)) return false;
    memcpy(link + sizeof(uint8_t[2 * SHA256_BYTES]), &time_us, sizeof time_us);
    memcpy(link + sizeof(uint8_t[2 * SHA256_BYTES]) + sizeof time_us, &size, sizeof size);
    memcpy(link + sizeof link - STEP_BYTES, before, STEP_BYTES);
    return sha256_of(link, sizeof link, sum);
}

static line *line_of(const char *label) {
    size_t at_line = 0;
    while (at_line < line_count && strcmp(lines[at_line].label, label) < 0) at_line++;
    if (at_line < line_count && strcmp(lines[at_line].label, label) == 0) return &lines[at_line];
    if (line_count == LINES_MAX) return NULL;
    memmove(&lines[at_line + 1], &lines[at_line], (line_count - at_line) * sizeof lines[0]);
    memset(&lines[at_line], 0, sizeof lines[0]);
    memcpy(lines[at_line].label, label, strlen(label));
    line_count++;
    return &lines[at_line];
}

static bool count_in(const char *label, const void *bytes, size_t length, int64_t time_us) {
    line *found = line_of(label);
    if (found == NULL) return false;
    found->records++;
    return chain(found->sum, bytes, length, time_us);
}

static void put_two(core_buf_t *label, uint64_t number) {
    if (number < 10u) core_buf_put_char(label, '0');
    core_buf_put_u64(label, number);
}

static void put_text(core_buf_t *label, core_str_t text) {
    core_buf_put_char(label, ' ');
    core_buf_put_str(label, text);
}

static void put_names(const declare_row *row, const unsigned char *wire, core_buf_t *label) {
    declare_view view = {0};
    if (row->wire_bytes == 0 || !declare_wire_read(wire, row->wire_bytes, row->row_kind, &view)) return;
    put_text(label, view.texts[0]);
    if (row->row_kind == DECLARE_ACTION) put_text(label, view.texts[1]);
}

static bool row_label(const unsigned char *payload, uint32_t length, core_buf_t *label) {
    static const char *const words[] = {"none", "tool", "family", "action", "server", "endpoint"};
    declare_row row;
    if (length < DECLARE_ROW_BYTES) return false;
    memcpy(&row, payload, sizeof row);
    if (row.row_kind > DECLARE_ENDPOINT || row.wire_bytes > length - DECLARE_ROW_BYTES) return false;
    core_buf_put_str(label, core_str_from_cstr("row "));
    put_two(label, row.address.system);
    core_buf_put_char(label, '.');
    core_buf_put_u64(label, row.address.slot);
    put_text(label, core_str_from_cstr(words[row.row_kind]));
    core_buf_put_char(label, ' ');
    put_two(label, row.row / 100u);
    put_two(label, row.row % 100u);
    put_names(&row, payload + DECLARE_ROW_BYTES, label);
    return true;
}

static void kind_label(const rawfile_record *record, const char *entry, core_buf_t *label) {
    core_buf_put_str(label, core_str_from_cstr("kind "));
    core_buf_put_str(label, core_str_from_cstr(club_application.systems[record->system - 1u]->name));
    put_text(label, core_str_from_cstr(entry));
    core_buf_put_char(label, ' ');
    put_two(label, record->head.kind / 100u);
    put_two(label, record->head.kind % 100u);
}

static const unsigned char *without_row_hash(const unsigned char *payload, uint32_t length) {
    if (length < ENDPOINTS_VERDICT_BYTES) return payload;
    memcpy(masked, payload, length);
    memset(masked + offsetof(endpoints_verdict, hash), 0, ENDPOINTS_HASH_BYTES);
    return masked;
}

static bool take_event(const rawfile_record *record) {
    core_buf_t label;
    const unsigned char *payload = record->payload;
    const char *entry;
    if (record->system == 0 || record->system > club_application.system_count) return false;
    entry = entry_name(record);
    memset(label_room, 0, sizeof label_room);
    if (entry == NULL || !core_buf_init(&label, label_room, sizeof label_room - 1u)) return false;
    if (strcmp(entry, "declare.row") == 0) {
        if (!row_label(payload, record->head.len, &label)) return false;
    } else {
        kind_label(record, entry, &label);
        if (strcmp(entry, "endpoints.verdict") == 0) payload = without_row_hash(payload, record->head.len);
    }
    return !core_buf_overflow(&label) && count_in(label_room, payload, record->head.len, record->head.time_us);
}

static bool take_record(core_str_t file, rawfile_record *record) {
    if (record->type == RAWFILE_COMMIT) return true;
    memcpy(before, latest, sizeof before);
    latest[0] = (uint16_t)record->type;
    latest[1] = record->system;
    latest[2] = record->head.kind;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) {
        return count_in(record->type == RAWFILE_OPEN ? "open" : "import", record->body, record->body_bytes, 0);
    }
    if (record->payload == NULL) {
        uint64_t from = record->origin.offset;
        if (from >= file.len || !rawfile_parse((const unsigned char *)file.ptr + from, (uint32_t)(file.len - from), from, &origin)) {
            return false;
        }
        record->payload = origin.payload;
    }
    return take_event(record);
}

static bool walk(core_str_t file) {
    const unsigned char *bytes = (const unsigned char *)file.ptr;
    uint64_t offset = RAWFILE_HEADER_BYTES;
    while (offset < file.len) {
        if (!rawfile_parse(bytes + offset, (uint32_t)(file.len - offset), offset, &current) || !take_record(file, &current)) return false;
        offset += current.size;
    }
    return offset == file.len;
}

static void put_sum(core_buf_t *out, const uint8_t sum[SHA256_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < SHOWN_BYTES; index++) {
        core_buf_put_char(out, digits[sum[index] >> 4]);
        core_buf_put_char(out, digits[sum[index] & 15u]);
    }
    core_buf_put_char(out, '\n');
}

bool phase3_summary(core_str_t file, core_buf_t *out) {
    line_count = 0;
    memset(latest, 0, sizeof latest);
    if (file.len <= RAWFILE_HEADER_BYTES || !build_plan() || !walk(file)) return false;
    for (size_t index = 0; index < line_count; index++) {
        core_buf_put_str(out, core_str_from_cstr(lines[index].label));
        core_buf_put_char(out, ' ');
        core_buf_put_u64(out, lines[index].records);
        core_buf_put_char(out, ' ');
        put_sum(out, lines[index].sum);
    }
    return !core_buf_overflow(out);
}

#include <stdio.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

typedef struct json_writer {
    char *json;
    uint32_t used;
    uint32_t cap;
    bool first;
} json_writer;

static const char *const contracts_menu[] = {NULL, "1", "2", "3", "99"};
static const char *const kinds_menu[] = {NULL, "\"part_time\"", "\"full_time\"", "\"owner\"", "\"civil\"", "\"boss\""};
static const char *const hours_menu[] = {NULL, "4", "8", "7.75", "0.5", "9"};
static const char *const references_menu[] = {NULL, "0", "1", "4", "5"};
static const char *const positions_menu[] = {NULL, "\"Bar\"", "\"door\"", "\"BOOTH\"", "\"Nope\""};
static const char *const roles_menu[] = {NULL, "\"none\"", "\"bar\"", "\"door\"", "\"Door\""};
static const char *const parts_menu[] = {NULL, "\"schedule\"", "\"hours\"", "\"Hours\""};

static const char *contract_text(uint8_t pick) {
    return contracts_menu[pick % (sizeof contracts_menu / sizeof contracts_menu[0])];
}

static const char *kind_text(uint8_t pick) {
    return kinds_menu[pick % (sizeof kinds_menu / sizeof kinds_menu[0])];
}

static const char *hours_text(uint8_t pick) {
    return hours_menu[pick % (sizeof hours_menu / sizeof hours_menu[0])];
}

static const char *reference_text(uint8_t pick) {
    return references_menu[pick % (sizeof references_menu / sizeof references_menu[0])];
}

static const char *end_text(uint8_t pick) {
    return pick % 11u == 10u ? "\"\"" : model_day_text(pick);
}

const char *model_position_text(uint8_t pick) {
    return positions_menu[pick % (sizeof positions_menu / sizeof positions_menu[0])];
}

const char *model_role_text(uint8_t pick) {
    return roles_menu[pick % (sizeof roles_menu / sizeof roles_menu[0])];
}

const char *model_part_text(uint8_t pick) {
    return parts_menu[pick % (sizeof parts_menu / sizeof parts_menu[0])];
}

static inline uint32_t put(char *json, uint32_t used, uint32_t cap, const char *piece) {
    size_t length = strlen(piece);
    if (used + length >= cap) return cap;
    memcpy(json + used, piece, length);
    return used + testfit_u32(length);
}

static inline void put_field(json_writer *writer, const char *name, const char *value) {
    if (value == NULL) return;
    writer->used = put(writer->json, writer->used, writer->cap, writer->first ? "\"" : ",\"");
    writer->used = put(writer->json, writer->used, writer->cap, name);
    writer->used = put(writer->json, writer->used, writer->cap, "\":");
    writer->used = put(writer->json, writer->used, writer->cap, value);
    writer->first = false;
}

static void write_contract(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "contract", contract_text(picks[0]));
    put_field(writer, "person", model_person_text(picks[1]));
    put_field(writer, "kind", kind_text(picks[2]));
    put_field(writer, "daily_hours", hours_text(picks[3]));
    put_field(writer, "start_date", model_day_text(picks[4]));
    put_field(writer, "end_date", end_text(picks[5]));
    put_field(writer, "reference_months", reference_text(picks[6]));
    put_field(writer, "period_start", model_month_text(picks[7]));
}

static void write_role(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "position", model_position_text(picks[0]));
    put_field(writer, "role", model_role_text(picks[1]));
}

static void write_report(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "month", model_month_text(picks[0]));
    put_field(writer, "to_month", model_month_text(picks[1]));
    put_field(writer, "person", model_person_text(picks[2]));
    put_field(writer, "offset", model_offset_text(picks[3]));
}

static void write_coverage(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "date", model_cover_text(0, picks[0]));
    put_field(writer, "from_date", model_cover_text(1, picks[1]));
    put_field(writer, "to_date", model_cover_text(2, picks[2]));
    put_field(writer, "offset", model_offset_text(picks[3]));
}

static void write_export(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "month", model_month_text(picks[0]));
    put_field(writer, "part", model_part_text(picks[1]));
    put_field(writer, "offset", model_offset_text(picks[2]));
}

static void write_month(json_writer *writer, const uint8_t *picks) {
    put_field(writer, "month", model_month_text(picks[0]));
}

static void write_overview(json_writer *writer, const model_call *call) {
    switch (call->tool - ASK_LABOUR_FIRST) {
    case 4: write_coverage(writer, call->picks); break;
    case 5: write_month(writer, call->picks); break;
    case 6: write_export(writer, call->picks); break;
    default: break;
    }
}

static void write_tool(json_writer *writer, const model_call *call) {
    switch (call->tool - ASK_LABOUR_FIRST) {
    case 1: write_contract(writer, call->picks); break;
    case 2: write_role(writer, call->picks); break;
    case 3: write_report(writer, call->picks); break;
    default: write_overview(writer, call); break;
    }
}

uint32_t labour_model_json(const model_call *call, char *json, uint32_t cap) {
    json_writer writer = {.json = json, .used = put(json, 0, cap, "{"), .cap = cap, .first = true};
    write_tool(&writer, call);
    if (call->stray) writer.used = put(writer.json, writer.used, writer.cap, writer.first ? "\"zz\":1" : ",\"zz\":1");
    writer.used = put(writer.json, writer.used, writer.cap, "}");
    return writer.used >= writer.cap ? 0u : writer.used;
}

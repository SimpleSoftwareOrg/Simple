#include <stdio.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

typedef enum model_menu_id {
    MODEL_MENU_CONTRACT = 0,
    MODEL_MENU_PERSON,
    MODEL_MENU_KIND,
    MODEL_MENU_HOURS,
    MODEL_MENU_DAY,
    MODEL_MENU_END,
    MODEL_MENU_REFERENCE,
    MODEL_MENU_MONTH,
    MODEL_MENU_POSITION,
    MODEL_MENU_ROLE,
    MODEL_MENU_OFFSET,
    MODEL_MENU_DATE,
    MODEL_MENU_FROM,
    MODEL_MENU_TO,
    MODEL_MENU_PART
} model_menu_id;

typedef struct model_key {
    const char *name;
    model_menu_id menu;
} model_key;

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

static const char *date_text(uint8_t pick) {
    return model_cover_text(0, pick);
}

static const char *from_text(uint8_t pick) {
    return model_cover_text(1, pick);
}

static const char *to_text(uint8_t pick) {
    return model_cover_text(2, pick);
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

static const char *menu_text_more(model_menu_id menu, uint8_t pick) {
    if (menu == MODEL_MENU_POSITION) return model_position_text(pick);
    if (menu == MODEL_MENU_ROLE) return model_role_text(pick);
    if (menu == MODEL_MENU_OFFSET) return model_offset_text(pick);
    if (menu == MODEL_MENU_DATE) return date_text(pick);
    if (menu == MODEL_MENU_FROM) return from_text(pick);
    if (menu == MODEL_MENU_TO) return to_text(pick);
    return model_part_text(pick);
}

static const char *menu_text(model_menu_id menu, uint8_t pick) {
    if (menu == MODEL_MENU_CONTRACT) return contract_text(pick);
    if (menu == MODEL_MENU_PERSON) return model_person_text(pick);
    if (menu == MODEL_MENU_KIND) return kind_text(pick);
    if (menu == MODEL_MENU_HOURS) return hours_text(pick);
    if (menu == MODEL_MENU_DAY) return model_day_text(pick);
    if (menu == MODEL_MENU_END) return end_text(pick);
    if (menu == MODEL_MENU_REFERENCE) return reference_text(pick);
    if (menu == MODEL_MENU_MONTH) return model_month_text(pick);
    return menu_text_more(menu, pick);
}

static const model_key contract_keys[] = {{"contract", MODEL_MENU_CONTRACT},
                                          {"person", MODEL_MENU_PERSON},
                                          {"kind", MODEL_MENU_KIND},
                                          {"daily_hours", MODEL_MENU_HOURS},
                                          {"start_date", MODEL_MENU_DAY},
                                          {"end_date", MODEL_MENU_END},
                                          {"reference_months", MODEL_MENU_REFERENCE},
                                          {"period_start", MODEL_MENU_MONTH}};
static const model_key role_keys[] = {{"position", MODEL_MENU_POSITION}, {"role", MODEL_MENU_ROLE}};
static const model_key report_keys[] = {{"month", MODEL_MENU_MONTH}, {"to_month", MODEL_MENU_MONTH},
                                        {"person", MODEL_MENU_PERSON}, {"offset", MODEL_MENU_OFFSET}};
static const model_key coverage_keys[] = {{"date", MODEL_MENU_DATE}, {"from_date", MODEL_MENU_FROM}, {"to_date", MODEL_MENU_TO},
                                          {"offset", MODEL_MENU_OFFSET}};
static const model_key approve_keys[] = {{"month", MODEL_MENU_MONTH}};
static const model_key export_keys[] = {{"month", MODEL_MENU_MONTH}, {"part", MODEL_MENU_PART},
                                        {"offset", MODEL_MENU_OFFSET}};

typedef struct model_keys {
    const model_key *keys;
    uint32_t count;
} model_keys;

static model_keys keys_of(uint16_t tool) {
    static const model_keys table[ASK_LABOUR_TOOLS] = {
        {NULL, 0},           {contract_keys, 8}, {role_keys, 2},   {report_keys, 4},
        {coverage_keys, 4},  {approve_keys, 1},  {export_keys, 3}};
    return table[tool - ASK_LABOUR_FIRST];
}

static uint32_t put(char *json, uint32_t used, uint32_t cap, const char *piece) {
    size_t length = strlen(piece);
    if (used + length >= cap) return cap;
    memcpy(json + used, piece, length);
    return used + testfit_u32(length);
}

uint32_t labour_model_json(const model_call *call, char *json, uint32_t cap) {
    model_keys keys = keys_of(call->tool);
    uint32_t used = put(json, 0, cap, "{");
    bool first = true;
    for (uint32_t index = 0; index < keys.count; index++) {
        const char *value = menu_text(keys.keys[index].menu, call->picks[index]);
        if (value == NULL) continue;
        used = put(json, used, cap, first ? "\"" : ",\"");
        used = put(json, used, cap, keys.keys[index].name);
        used = put(json, used, cap, "\":");
        used = put(json, used, cap, value);
        first = false;
    }
    if (call->stray) used = put(json, used, cap, first ? "\"zz\":1" : ",\"zz\":1");
    used = put(json, used, cap, "}");
    return used >= cap ? 0u : used;
}

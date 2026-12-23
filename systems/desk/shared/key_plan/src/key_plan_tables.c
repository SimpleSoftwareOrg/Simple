#include <stddef.h>

#include "systems/desk/shared/key_plan/key_plan.h"
#include "systems/desk/shared/key_plan/src/key_plan_tables.h"

typedef struct key_plan_row {
    uint16_t plain;
    uint16_t shifted;
    uint16_t key_code;
} key_plan_row;

static const key_plan_row key_plan_ascii_rows[] = {
    {'1', '!', GUEST_KEY_1},          {'2', '@', GUEST_KEY_2},          {'3', '#', GUEST_KEY_3},
    {'4', '$', GUEST_KEY_4},          {'5', '%', GUEST_KEY_5},          {'6', '^', GUEST_KEY_6},
    {'7', '&', GUEST_KEY_7},          {'8', '*', GUEST_KEY_8},          {'9', '(', GUEST_KEY_9},
    {'0', ')', GUEST_KEY_0},          {'-', '_', GUEST_KEY_MINUS},      {'=', '+', GUEST_KEY_EQUAL},
    {'[', '{', GUEST_KEY_LBRACKET},   {']', '}', GUEST_KEY_RBRACKET},   {'\\', '|', GUEST_KEY_BACKSLASH},
    {';', ':', GUEST_KEY_SEMICOLON},  {'\'', '"', GUEST_KEY_APOSTROPHE}, {'`', '~', GUEST_KEY_GRAVE},
    {',', '<', GUEST_KEY_COMMA},      {'.', '>', GUEST_KEY_PERIOD},     {'/', '?', GUEST_KEY_SLASH},
};

static const key_plan_row key_plan_alt_rows[] = {
    {0x0430, 0x0410, GUEST_KEY_A},          {0x0431, 0x0411, GUEST_KEY_B},
    {0x0446, 0x0426, GUEST_KEY_C},          {0x0434, 0x0414, GUEST_KEY_D},
    {0x0435, 0x0415, GUEST_KEY_E},          {0x0444, 0x0424, GUEST_KEY_F},
    {0x0433, 0x0413, GUEST_KEY_G},          {0x0445, 0x0425, GUEST_KEY_H},
    {0x0438, 0x0418, GUEST_KEY_I},          {0x0439, 0x0419, GUEST_KEY_J},
    {0x043A, 0x041A, GUEST_KEY_K},          {0x043B, 0x041B, GUEST_KEY_L},
    {0x043C, 0x041C, GUEST_KEY_M},          {0x043D, 0x041D, GUEST_KEY_N},
    {0x043E, 0x041E, GUEST_KEY_O},          {0x043F, 0x041F, GUEST_KEY_P},
    {0x044F, 0x042F, GUEST_KEY_Q},          {0x0440, 0x0420, GUEST_KEY_R},
    {0x0441, 0x0421, GUEST_KEY_S},          {0x0442, 0x0422, GUEST_KEY_T},
    {0x0443, 0x0423, GUEST_KEY_U},          {0x0436, 0x0416, GUEST_KEY_V},
    {0x0432, 0x0412, GUEST_KEY_W},          {0x044C, 0x042C, GUEST_KEY_X},
    {0x044A, 0x042A, GUEST_KEY_Y},          {0x0437, 0x0417, GUEST_KEY_Z},
    {0x0447, 0x0427, GUEST_KEY_GRAVE},      {0x0448, 0x0428, GUEST_KEY_LBRACKET},
    {0x0449, 0x0429, GUEST_KEY_RBRACKET},   {0x044E, 0x042E, GUEST_KEY_BACKSLASH},
    {0x2013, 0x2014, GUEST_KEY_MINUS},      {0x201E, 0x00AB, GUEST_KEY_COMMA},
    {0x201C, 0x00BB, GUEST_KEY_PERIOD},     {0x2026, 0x2116, GUEST_KEY_SLASH},
    {0x2019, 0x201D, GUEST_KEY_APOSTROPHE}, {0x20AC, 0x00A3, GUEST_KEY_4},
};

static bool key_plan_found(key_plan_key *key, uint16_t key_code, bool shift) {
    *key = (key_plan_key){.key_code = key_code, .shift = shift};
    return true;
}

static bool key_plan_row_key(const key_plan_row *rows, size_t count, uint32_t code_point, key_plan_key *key) {
    for (size_t index = 0; index < count; index++) {
        if (rows[index].plain == code_point) return key_plan_found(key, rows[index].key_code, false);
        if (rows[index].shifted == code_point) return key_plan_found(key, rows[index].key_code, true);
    }
    return false;
}

static bool key_plan_letter(uint32_t code_point, key_plan_key *key) {
    for (uint16_t offset = 0; offset <= 'z' - 'a'; offset++) {
        if (code_point == (uint32_t)'a' + offset) return key_plan_found(key, GUEST_KEY_A + offset, false);
        if (code_point == (uint32_t)'A' + offset) return key_plan_found(key, GUEST_KEY_A + offset, true);
    }
    return false;
}

static bool key_plan_space(uint32_t code_point, key_plan_key *key) {
    if (code_point == ' ') return key_plan_found(key, GUEST_KEY_SPACE, false);
    if (code_point == '\n') return key_plan_found(key, GUEST_KEY_ENTER, true);
    if (code_point == '\t') return key_plan_found(key, GUEST_KEY_TAB, false);
    return false;
}

bool key_plan_ascii_key(uint32_t code_point, key_plan_key *key) {
    if (key_plan_letter(code_point, key) || key_plan_space(code_point, key)) return true;
    return key_plan_row_key(key_plan_ascii_rows, sizeof key_plan_ascii_rows / sizeof key_plan_ascii_rows[0],
                            code_point, key);
}

bool key_plan_alt_key(uint32_t code_point, key_plan_key *key) {
    return key_plan_row_key(key_plan_alt_rows, sizeof key_plan_alt_rows / sizeof key_plan_alt_rows[0], code_point, key);
}

bool key_plan_layout_key(uint16_t key_code) {
    for (size_t index = 0; index < sizeof key_plan_alt_rows / sizeof key_plan_alt_rows[0]; index++) {
        if (key_plan_alt_rows[index].key_code == key_code) return true;
    }
    return false;
}

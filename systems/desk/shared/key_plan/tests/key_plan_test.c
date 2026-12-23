#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/shared/key_plan/key_plan.h"

typedef struct pinned_key {
    uint32_t code_point;
    uint16_t key_code;
    bool shift;
} pinned_key;

static const pinned_key pinned[] = {
    {0x0430, GUEST_KEY_A, false},
    {0x0410, GUEST_KEY_A, true},
    {0x0431, GUEST_KEY_B, false},
    {0x0411, GUEST_KEY_B, true},
    {0x0446, GUEST_KEY_C, false},
    {0x0426, GUEST_KEY_C, true},
    {0x0434, GUEST_KEY_D, false},
    {0x0414, GUEST_KEY_D, true},
    {0x0435, GUEST_KEY_E, false},
    {0x0415, GUEST_KEY_E, true},
    {0x0444, GUEST_KEY_F, false},
    {0x0424, GUEST_KEY_F, true},
    {0x0433, GUEST_KEY_G, false},
    {0x0413, GUEST_KEY_G, true},
    {0x0445, GUEST_KEY_H, false},
    {0x0425, GUEST_KEY_H, true},
    {0x0438, GUEST_KEY_I, false},
    {0x0418, GUEST_KEY_I, true},
    {0x0439, GUEST_KEY_J, false},
    {0x0419, GUEST_KEY_J, true},
    {0x043A, GUEST_KEY_K, false},
    {0x041A, GUEST_KEY_K, true},
    {0x043B, GUEST_KEY_L, false},
    {0x041B, GUEST_KEY_L, true},
    {0x043C, GUEST_KEY_M, false},
    {0x041C, GUEST_KEY_M, true},
    {0x043D, GUEST_KEY_N, false},
    {0x041D, GUEST_KEY_N, true},
    {0x043E, GUEST_KEY_O, false},
    {0x041E, GUEST_KEY_O, true},
    {0x043F, GUEST_KEY_P, false},
    {0x041F, GUEST_KEY_P, true},
    {0x044F, GUEST_KEY_Q, false},
    {0x042F, GUEST_KEY_Q, true},
    {0x0440, GUEST_KEY_R, false},
    {0x0420, GUEST_KEY_R, true},
    {0x0441, GUEST_KEY_S, false},
    {0x0421, GUEST_KEY_S, true},
    {0x0442, GUEST_KEY_T, false},
    {0x0422, GUEST_KEY_T, true},
    {0x0443, GUEST_KEY_U, false},
    {0x0423, GUEST_KEY_U, true},
    {0x0436, GUEST_KEY_V, false},
    {0x0416, GUEST_KEY_V, true},
    {0x0432, GUEST_KEY_W, false},
    {0x0412, GUEST_KEY_W, true},
    {0x044C, GUEST_KEY_X, false},
    {0x042C, GUEST_KEY_X, true},
    {0x044A, GUEST_KEY_Y, false},
    {0x042A, GUEST_KEY_Y, true},
    {0x0437, GUEST_KEY_Z, false},
    {0x0417, GUEST_KEY_Z, true},
    {0x0447, GUEST_KEY_GRAVE, false},
    {0x0427, GUEST_KEY_GRAVE, true},
    {0x0448, GUEST_KEY_LBRACKET, false},
    {0x0428, GUEST_KEY_LBRACKET, true},
    {0x0449, GUEST_KEY_RBRACKET, false},
    {0x0429, GUEST_KEY_RBRACKET, true},
    {0x044E, GUEST_KEY_BACKSLASH, false},
    {0x042E, GUEST_KEY_BACKSLASH, true},
    {0x2013, GUEST_KEY_MINUS, false},
    {0x2014, GUEST_KEY_MINUS, true},
    {0x201E, GUEST_KEY_COMMA, false},
    {0x00AB, GUEST_KEY_COMMA, true},
    {0x201C, GUEST_KEY_PERIOD, false},
    {0x00BB, GUEST_KEY_PERIOD, true},
    {0x2026, GUEST_KEY_SLASH, false},
    {0x2116, GUEST_KEY_SLASH, true},
    {0x2019, GUEST_KEY_APOSTROPHE, false},
    {0x201D, GUEST_KEY_APOSTROPHE, true},
    {0x20AC, GUEST_KEY_4, false},
    {0x00A3, GUEST_KEY_4, true},
};

static void expect_steps(ctest_t *test, uint32_t code_point, const key_plan_step *want, uint32_t count) {
    key_plan_step got[KEY_PLAN_STEPS_MAX];
    CHECK_EQ_U64(test, key_plan_code_point(code_point, got), count);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, got[index].key_code, want[index].key_code);
        CHECK_EQ_U64(test, got[index].pressed, want[index].pressed);
    }
}

static void expect_alt(ctest_t *test, const pinned_key *entry) {
    key_plan_step plain[] = {{GUEST_KEY_ALT_RIGHT, 1, 0}, {entry->key_code, 1, 0}, {entry->key_code, 0, 0},
                             {GUEST_KEY_ALT_RIGHT, 0, 0}};
    key_plan_step shifted[] = {{GUEST_KEY_ALT_RIGHT, 1, 0}, {GUEST_KEY_SHIFT, 1, 0}, {entry->key_code, 1, 0},
                               {entry->key_code, 0, 0},     {GUEST_KEY_SHIFT, 0, 0}, {GUEST_KEY_ALT_RIGHT, 0, 0}};
    if (entry->shift) expect_steps(test, entry->code_point, shifted, 6);
    else expect_steps(test, entry->code_point, plain, 4);
    CHECK(test, key_plan_layout_key(entry->key_code));
}

static void t_the_72_characters_of_the_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof pinned / sizeof pinned[0], 72);
    for (size_t index = 0; index < sizeof pinned / sizeof pinned[0]; index++) expect_alt(test, &pinned[index]);
}

static void t_the_bulgarian_alphabet_uses_the_layout(ctest_t *test) {
    const char *text =
        "абвгдежзийклмнопрстуфхцчшщъьюяАБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЬЮЯ„“–€№";
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    size_t characters = 0;
    for (size_t offset = 0; offset < strlen(text); characters++) {
        uint32_t code_point = 0;
        offset += key_plan_decode((const uint8_t *)text + offset, strlen(text) - offset, &code_point);
        CHECK(test, key_plan_code_point(code_point, steps) > 0);
        CHECK_EQ_U64(test, steps[0].key_code, GUEST_KEY_ALT_RIGHT);
    }
    CHECK_EQ_U64(test, characters, 65);
}

static void t_ascii_uses_its_own_key(ctest_t *test) {
    key_plan_step upper[] = {
        {GUEST_KEY_SHIFT, 1, 0}, {GUEST_KEY_A, 1, 0}, {GUEST_KEY_A, 0, 0}, {GUEST_KEY_SHIFT, 0, 0}};
    key_plan_step four[] = {{GUEST_KEY_4, 1, 0}, {GUEST_KEY_4, 0, 0}};
    key_plan_step line[] = {
        {GUEST_KEY_SHIFT, 1, 0}, {GUEST_KEY_ENTER, 1, 0}, {GUEST_KEY_ENTER, 0, 0}, {GUEST_KEY_SHIFT, 0, 0}};
    expect_steps(test, 'A', upper, 4);
    expect_steps(test, '4', four, 2);
    expect_steps(test, '\n', line, 4);
    CHECK(test, !key_plan_layout_key(GUEST_KEY_F4));
    CHECK(test, !key_plan_layout_key(GUEST_KEY_SPACE));
}

static void t_another_character_is_typed_by_its_number(ctest_t *test) {
    key_plan_step emoji[] = {{GUEST_KEY_CTRL, 1, 0},  {GUEST_KEY_SHIFT, 1, 0}, {GUEST_KEY_U, 1, 0},
                             {GUEST_KEY_U, 0, 0},     {GUEST_KEY_SHIFT, 0, 0}, {GUEST_KEY_CTRL, 0, 0},
                             {GUEST_KEY_1, 1, 0},     {GUEST_KEY_1, 0, 0},     {GUEST_KEY_F, 1, 0},
                             {GUEST_KEY_F, 0, 0},     {GUEST_KEY_3, 1, 0},     {GUEST_KEY_3, 0, 0},
                             {GUEST_KEY_8, 1, 0},     {GUEST_KEY_8, 0, 0},     {GUEST_KEY_9, 1, 0},
                             {GUEST_KEY_9, 0, 0},     {GUEST_KEY_SPACE, 1, 0}, {GUEST_KEY_SPACE, 0, 0}};
    key_plan_step longest[KEY_PLAN_STEPS_MAX];
    expect_steps(test, 0x1F389, emoji, 18);
    CHECK_EQ_U64(test, key_plan_code_point(0x10FFFF, longest), 20);
}

static void t_what_is_no_text_is_refused(ctest_t *test) {
    const uint32_t refused[] = {0, 7, '\r', 0x1B, 0x1F, 0x7F, 0x80, 0x9F, 0xD800, 0xDFFF, 0x110000, UINT32_MAX};
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_U64(test, key_plan_code_point(refused[index], steps), 0);
    }
    CHECK(test, key_plan_code_point(0xA0, steps) > 0);
}

static void t_a_text_is_counted_as_a_whole(ctest_t *test) {
    const uint8_t mixed[] = "a Я\xF0\x9F\x8E\x89";
    const uint8_t broken[] = {'a', 0xD0};
    const uint8_t bell[] = {'a', 7};
    uint64_t count = 0;
    CHECK(test, key_plan_text_count(mixed, sizeof mixed - 1u, &count));
    CHECK_EQ_U64(test, count, 2 + 2 + 6 + 18);
    CHECK(test, !key_plan_text_count(broken, sizeof broken, &count));
    CHECK(test, !key_plan_text_count(bell, sizeof bell, &count));
    CHECK(test, key_plan_text_count(mixed, 0, &count));
    CHECK_EQ_U64(test, count, 0);
}

CTEST_SUITE("key_plan", {"the_72_characters_of_the_layout", t_the_72_characters_of_the_layout},
            {"the_bulgarian_alphabet_uses_the_layout", t_the_bulgarian_alphabet_uses_the_layout},
            {"ascii_uses_its_own_key", t_ascii_uses_its_own_key},
            {"another_character_is_typed_by_its_number", t_another_character_is_typed_by_its_number},
            {"what_is_no_text_is_refused", t_what_is_no_text_is_refused},
            {"a_text_is_counted_as_a_whole", t_a_text_is_counted_as_a_whole})

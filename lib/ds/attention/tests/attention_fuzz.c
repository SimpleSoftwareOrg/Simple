#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/attention/tests/attention_kit.h"

enum { NEAR_SIGNS = 48, RAW_SIGNS = 16, NEAR_DAY_S = 1000, NEAR_DAYS = 40 };

static attention g_person;
static attention g_before;
static attention_sign g_signs[NEAR_SIGNS];
static uint64_t g_begins_s[NEAR_DAYS + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void try_near(const uint8_t *data, size_t size) {
    const attention_rule rule = {.target_s = 200, .limit_s = 400, .decisions_most = 1, .busy_days = 2, .days_least = 3};
    uint64_t at_s = 0;
    uint32_t count = 0;
    for (uint32_t day = 0; day <= NEAR_DAYS; day++) g_begins_s[day] = (uint64_t)day * NEAR_DAY_S;
    for (; count < NEAR_SIGNS && size / 2 > count; count++) {
        uint8_t bits = data[2 * count + 1];
        attention_kind kind = (attention_kind)(bits % 4 + ATTENTION_BEGIN);
        at_s += 3u * data[2 * count];
        uint32_t day = at_s / NEAR_DAY_S & UINT32_MAX;
        g_signs[count] = (attention_sign){at_s, g_begins_s[day + 1], bits / 4 % 4, day, kind};
        require(attention_add(&g_person, &g_signs[count]));
    }
    attention_kit_paint(g_signs, count);
    require(attention_kit_agrees(&g_person, &rule, g_begins_s));
}

static void try_raw(const uint8_t *data, size_t size) {
    attention_rule rule = attention_usual();
    for (uint32_t index = 0; index < RAW_SIGNS && size / sizeof(attention_sign) > index; index++) {
        attention_sign sign;
        memcpy(&sign, data + index * sizeof sign, sizeof sign);
        g_before = g_person;
        bool taken = attention_add(&g_person, &sign);
        require(taken || memcmp(&g_before, &g_person, sizeof g_person) == 0);
        require(g_person.at_s >= g_before.at_s && g_person.day >= g_before.day);
        attention_report week = attention_week(&rule, &g_person);
        require(week.days <= ATTENTION_DAYS && week.busy_days <= week.days);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_person, 0, sizeof g_person);
    if (size == 0) return 0;
    if (data[0] % 2 == 1) {
        try_near(data + 1, size - 1);
    } else {
        try_raw(data + 1, size - 1);
    }
    return 0;
}

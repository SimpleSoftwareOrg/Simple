#include "systems/front/notify/catalog/tests/full_list_model.h"

#include <string.h>

#include "systems/front/notify/catalog/notify_catalog.h"

enum { HALF = 128, HOUR_S = 3600, MICROS = 1000000 };

uint8_t full_list_reason(uint8_t pick) {
    return pick < HALF ? NOTIFY_REJECT_LIST_FULL : pick;
}

static uint32_t second_of(int64_t second) {
    uint32_t low = 0;
    if (second >= 0 && second <= (int64_t)UINT32_MAX) memcpy(&low, &second, sizeof low);
    return low;
}

uint32_t full_list_until(uint8_t pick, int64_t time_us) {
    static const int32_t after[] = {-HOUR_S, -1, 0, 1, 2, HOUR_S - 1, HOUR_S, HOUR_S + 1};
    uint8_t choice = pick % (2u * sizeof after / sizeof after[0]);
    if (choice >= sizeof after / sizeof after[0]) return pick == UINT8_MAX ? UINT32_MAX : 0u;
    return second_of(time_us / MICROS + after[choice]);
}

void full_list_rejected(uint32_t *until_s, uint8_t reason, int64_t time_us) {
    if (reason != NOTIFY_REJECT_LIST_FULL) return;
    *until_s = time_us < MICROS ? 0u : second_of(time_us / MICROS + HOUR_S);
}

uint32_t full_list_left(uint32_t until_s, int64_t time_us) {
    int64_t now_s = time_us / MICROS;
    if (until_s == 0 || now_s >= (int64_t)until_s || now_s + HOUR_S < (int64_t)until_s) return 0;
    return second_of((int64_t)until_s - now_s);
}

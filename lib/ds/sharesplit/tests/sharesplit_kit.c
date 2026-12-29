#include "lib/ds/sharesplit/tests/sharesplit_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"

static sharesplit_book g_book;
static sharesplit_kit_result g_result;

sharesplit_run sharesplit_kit_run(uint64_t run, uint64_t list_price) {
    return (sharesplit_run){run, list_price, true};
}

sharesplit_run sharesplit_kit_unpriced(uint64_t run) {
    return (sharesplit_run){run, 900, false};
}

const sharesplit_kit_result *sharesplit_kit_add(const sharesplit_kit_case *given) {
    sharesplit_question question = {given->runs, given->count, given->before_ppm, given->after_ppm};
    g_result = (sharesplit_kit_result){.taken = false};
    for (uint32_t index = 0; index < SHARESPLIT_KIT_RUNS; index++) {
        g_result.parts[index] = (sharesplit_part){UINT64_MAX, UINT64_MAX, true};
    }
    g_result.taken = sharesplit_add(&g_book, &question, g_result.parts, &g_result.answer);
    return &g_result;
}

const sharesplit_kit_result *sharesplit_kit_one(uint64_t list_price, uint32_t rise_ppm) {
    sharesplit_kit_case given = {0, rise_ppm, 1, {sharesplit_kit_run(1, list_price)}};
    return sharesplit_kit_add(&given);
}

sharesplit_book *sharesplit_kit_book(uint32_t rises, uint64_t list_price, uint32_t rise_ppm) {
    g_book = (sharesplit_book){0};
    for (uint32_t index = 0; index < rises; index++) {
        if (!sharesplit_kit_one(list_price, rise_ppm)->taken) return NULL;
    }
    return &g_book;
}

const sharesplit_kit_result *sharesplit_kit_first(const sharesplit_kit_case *given) {
    return sharesplit_kit_book(0, 0, 0) != NULL ? sharesplit_kit_add(given) : NULL;
}

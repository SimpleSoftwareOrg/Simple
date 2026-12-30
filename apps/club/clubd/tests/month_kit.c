#include "apps/club/clubd/tests/month_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { MONTH_CALL_BYTES = 512, MONTH_NIGHTS = 31, MONTH_LINES = 48, MONTH_COSTS = 42, MONTH_EVENT_NIGHTS = 12, MONTH_EVENTS = 24, MONTH_SYNC_MS = 30000,
       MONTH_DAY_BYTES = 16 };

bool month_kit_call(const char *tool, const char *arguments) {
    static char confirmed[MONTH_CALL_BYTES];
    bool fine = keys_kit_call("caller01", tool, arguments);
    const char *seen = strstr(keys_kit_reply, "seen ");
    unsigned number = 0;
    if (seen == NULL || strstr(keys_kit_reply, "confirm true") == NULL || sscanf(seen, "seen %u", &number) != 1) return fine;
    (void)snprintf(confirmed, sizeof confirmed, "%s,\"confirm\":true,\"seen\":%u", arguments, number);
    return keys_kit_call("caller01", tool, confirmed);
}

bool month_kit_income(uint32_t day, uint32_t bar) {
    static char arguments[MONTH_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"set_income\",\"date\":\"2026-12-%02u\",\"bar\":%u,\"door\":0", day, bar);
    return month_kit_call("money", arguments);
}

bool month_kit_line(const char *name, const char *result, uint32_t amount) {
    static char arguments[MONTH_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"add_cost_line\",\"name\":\"%s\",\"how\":\"per_month\",\"result\":\"%s\"",
                   name, result);
    if (!month_kit_call("money", arguments)) return false;
    if (amount == 0) return true;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"set_cost_rate\",\"line\":\"%s\",\"from\":\"2026-01-01\",\"amount\":%u,\"vat\":0",
                   name, amount);
    return month_kit_call("money", arguments);
}

bool month_kit_look(const char *month, uint32_t wide) {
    static char target[MONTH_CALL_BYTES];
    (void)snprintf(target, sizeof target, "/look?at=/money/%s&wide=%u&line=36", month, wide);
    return page_kit_get(target, "page01") == 200;
}

bool month_kit_full_book(void) {
    static char name[64];
    for (uint32_t index = 0; index < MONTH_LINES; index++) {
        (void)snprintf(name, sizeof name, "%02u Разход с пълно дълго име.", index);
        const char *result = index < MONTH_COSTS ? "cost" : "investment";
        if (!month_kit_line(name, result, index % 13u == 5u ? 0 : 1000u + index * 10u)) return false;
    }
    return true;
}

bool month_kit_first_nights(uint32_t nights) {
    for (uint32_t day = 1; day <= nights; day++) {
        if (!month_kit_income(day, 12410)) return false;
    }
    return true;
}

bool month_kit_two_events_a_night(void) {
    static const char *names[MONTH_EVENTS];
    static const char *days[MONTH_EVENTS];
    static char day[MONTH_EVENT_NIGHTS][MONTH_DAY_BYTES];
    for (uint32_t index = 0; index < MONTH_EVENTS; index++) {
        uint32_t night = index / 2u;
        (void)snprintf(day[night], MONTH_DAY_BYTES, "2026-12-%02u", MONTH_NIGHTS - night);
        days[index] = day[night];
        names[index] = index % 2u == 0 ? "Вечер на много дългите имена о" : "Нощ на още по-дългите имена оо";
    }
    keys_kit_sent.days = days;
    keys_kit_sent.nights = names;
    keys_kit_sent.events = MONTH_EVENTS;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") &&
           hostsim_run_for(&clubd_kit_sim, MONTH_SYNC_MS) == HOSTSIM_RUNNING;
}

uint32_t month_kit_kept(void) {
    const char *from = strstr(page_kit_reply, "\"weight\":[");
    for (uint32_t comma = 0; from != NULL && comma < 3; comma++) from = strchr(from + 1, ',');
    return from == NULL ? UINT32_MAX : testfit_u32(strtoul(from + 1, NULL, 10));
}

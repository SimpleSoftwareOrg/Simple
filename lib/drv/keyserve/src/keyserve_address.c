#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

enum { KEYSERVE_DECIMAL = 10 };

typedef struct keyserve_place {
    const char *path;
    keyserve_route route;
} keyserve_place;

static const keyserve_place KEYSERVE_PLACES[] = {{"/keys", KEYSERVE_ROUTE_PAGE},
                                                 {"/keys/app.js", KEYSERVE_ROUTE_SCRIPT},
                                                 {"/keys/app.css", KEYSERVE_ROUTE_STYLE},
                                                 {"/keys/list", KEYSERVE_ROUTE_LIST},
                                                 {"/keys/screen", KEYSERVE_ROUTE_SCREEN},
                                                 {"/keys/screen/again", KEYSERVE_ROUTE_SCREEN_AGAIN},
                                                 {"/keys/shell.js", KEYSERVE_ROUTE_SHELL}};

static const keyserve_place KEYSERVE_ENDINGS[] = {{"", KEYSERVE_ROUTE_SET},
                                                  {"/back", KEYSERVE_ROUTE_BACK},
                                                  {"/remove", KEYSERVE_ROUTE_REMOVE}};

static const char KEYSERVE_FRONT[] = "/keys/";

bool keyserve_changes_a_key(keyserve_route route) {
    return route == KEYSERVE_ROUTE_SET || route == KEYSERVE_ROUTE_BACK || route == KEYSERVE_ROUTE_REMOVE;
}

const char *keyserve_method_of(keyserve_route route) {
    if (route == KEYSERVE_ROUTE_SET) return "PUT";
    return keyserve_changes_a_key(route) ? "POST" : "GET";
}

static bool keyserve_digit(webhead_bytes text, size_t place) {
    return place < text.len && text.bytes[place] >= '0' && text.bytes[place] <= '9';
}

bool keyserve_fits(uint64_t whole, uint32_t *part) {
    if (whole > UINT32_MAX) return false;
    memcpy(part, &whole, sizeof *part);
    return true;
}

static bool keyserve_number_read(webhead_bytes text, size_t *place, uint32_t *number) {
    uint64_t total = 0;
    size_t start = *place;
    size_t cursor = start;
    while (keyserve_digit(text, cursor) && total <= UINT32_MAX) {
        total = total * KEYSERVE_DECIMAL + text.bytes[cursor] - '0';
        cursor++;
    }
    if (cursor == start || (text.bytes[start] == '0' && cursor - start > 1u)) return false;
    *place = cursor;
    return keyserve_fits(total, number);
}

static keyserve_route keyserve_route_in(const keyserve_place *places, size_t count, webhead_bytes text) {
    for (size_t index = 0; index < count; index++) {
        if (webhead_equal(text, core_str_from_cstr(places[index].path))) return places[index].route;
    }
    return KEYSERVE_ROUTE_NONE;
}

static bool keyserve_run_read(webhead_bytes text, size_t *place, char *run) {
    size_t start = *place;
    if (text.len <= start + KEYSERVE_RUN_SIGNS || text.bytes[start + KEYSERVE_RUN_SIGNS] != '/') return false;
    for (size_t index = start; index < start + KEYSERVE_RUN_SIGNS; index++) {
        if (!keyserve_digit(text, index) && (text.bytes[index] < 'a' || text.bytes[index] > 'f')) return false;
    }
    memcpy(run, text.bytes + start, KEYSERVE_RUN_SIGNS);
    *place = start + KEYSERVE_RUN_SIGNS + 1u;
    return true;
}

static keyserve_address keyserve_key_address(webhead_bytes target) {
    keyserve_address address = {.route = KEYSERVE_ROUTE_NONE, .number = 0, .change = 0, .run = {0}};
    keyserve_address none = address;
    size_t place = sizeof KEYSERVE_FRONT - 1u;
    webhead_bytes ending;
    if (target.len <= place || memcmp(target.bytes, KEYSERVE_FRONT, place) != 0) return none;
    if (!keyserve_run_read(target, &place, address.run)) return none;
    if (!keyserve_number_read(target, &place, &address.number)) return none;
    if (place >= target.len || target.bytes[place] != '/') return none;
    place++;
    if (!keyserve_number_read(target, &place, &address.change)) return none;
    ending = (webhead_bytes){.bytes = target.bytes + place, .len = target.len - place};
    address.route = keyserve_route_in(KEYSERVE_ENDINGS, sizeof KEYSERVE_ENDINGS / sizeof KEYSERVE_ENDINGS[0], ending);
    return address.route == KEYSERVE_ROUTE_NONE ? none : address;
}

keyserve_address keyserve_address_read(webhead_bytes target) {
    keyserve_address address = {.route = KEYSERVE_ROUTE_NONE, .number = 0, .change = 0, .run = {0}};
    address.route = keyserve_route_in(KEYSERVE_PLACES, sizeof KEYSERVE_PLACES / sizeof KEYSERVE_PLACES[0], target);
    return address.route == KEYSERVE_ROUTE_NONE ? keyserve_key_address(target) : address;
}

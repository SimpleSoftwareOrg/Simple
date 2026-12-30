#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

static const char PAGESERVE_OWN_FILES[] = "/app/";
static const char PAGESERVE_SIGNED_IN[] = "/app/in";
static const char PAGESERVE_LOOK_PATH[] = "/look";
static const char PAGESERVE_MARK_PATH[] = "/look?mark";
static const char PAGESERVE_RECEIPT_PATH[] = "/receipt";
static const char PAGESERVE_PRESS_PATH[] = "/press";
static const char PAGESERVE_PRESS_DIR[] = "/press/";
static const char *const PAGESERVE_FRONTS[] = {"/app/", "/ui/", "/cdn-cgi/", "/pic/"};
static const char *const PAGESERVE_TAKEN[] = {"/look", "/press", "/text", "/receipt", "/pic-ok"};

static bool pageserve_path_sign(unsigned char code) {
    if ((code >= 'a' && code <= 'z') || (code >= '0' && code <= '9')) return true;
    return code == '/' || code == '_' || code == '.' || code == '-';
}

static bool pageserve_path_sound(webhead_bytes path) {
    if (path.len == 0 || path.len > PAGESERVE_AT_BYTES || path.bytes[0] != '/') return false;
    for (size_t index = 0; index < path.len; index++) {
        if (!pageserve_path_sign(path.bytes[index])) return false;
        if (index > 0 && path.bytes[index] == path.bytes[index - 1u] && (path.bytes[index] == '.' || path.bytes[index] == '/')) return false;
    }
    return true;
}

static bool pageserve_begins(webhead_bytes path, const char *front) {
    core_str_t text = core_str_from_cstr(front);
    return path.len >= text.len && memcmp(path.bytes, text.ptr, text.len) == 0;
}

static bool pageserve_path_taken(webhead_bytes path) {
    for (size_t index = 0; index < sizeof PAGESERVE_FRONTS / sizeof PAGESERVE_FRONTS[0]; index++) {
        if (pageserve_begins(path, PAGESERVE_FRONTS[index])) return true;
    }
    for (size_t index = 0; index < sizeof PAGESERVE_TAKEN / sizeof PAGESERVE_TAKEN[0]; index++) {
        if (webhead_equal(path, core_str_from_cstr(PAGESERVE_TAKEN[index]))) return true;
    }
    return false;
}

webhead_bytes pageserve_path_part(webhead_bytes target) {
    size_t end = 0;
    while (end < target.len && target.bytes[end] != '?') end++;
    return (webhead_bytes){.bytes = target.bytes, .len = end};
}

pageserve_route pageserve_path_route(webhead_bytes path) {
    if (pageserve_path_taken(path)) return PAGESERVE_ROUTE_NONE;
    return pageserve_path_sound(path) ? PAGESERVE_ROUTE_SHELL : PAGESERVE_ROUTE_BAD;
}

static pageserve_route pageserve_other_route(webhead_bytes target) {
    if (webhead_equal(target, core_str_from_cstr(PAGESERVE_RECEIPT_PATH))) return PAGESERVE_ROUTE_RECEIPT;
    return pageserve_path_route(pageserve_path_part(target));
}

pageserve_place pageserve_place_of(const pageserve *driver, webhead_bytes target) {
    pageserve_place place = {.route = PAGESERVE_ROUTE_NONE, .kept = false, .file = NULL};
    webhead_bytes path = pageserve_path_part(target);
    size_t front = sizeof PAGESERVE_OWN_FILES - 1u;
    if (webhead_equal(path, core_str_from_cstr(PAGESERVE_SIGNED_IN))) {
        place.route = PAGESERVE_ROUTE_SIGNED_IN;
    } else if (webhead_equal(path, core_str_from_cstr(PAGESERVE_LOOK_PATH))) {
        bool mark = driver->config.asks.marks && webhead_equal(target, core_str_from_cstr(PAGESERVE_MARK_PATH));
        place.route = mark ? PAGESERVE_ROUTE_MARK : PAGESERVE_ROUTE_LOOK;
    } else if (pageserve_presses_on(&driver->config.presses) &&
               (webhead_equal(path, core_str_from_cstr(PAGESERVE_PRESS_PATH)) || pageserve_begins(path, PAGESERVE_PRESS_DIR))) {
        place.route = webhead_equal(target, core_str_from_cstr(PAGESERVE_PRESS_PATH)) ? PAGESERVE_ROUTE_PRESS : PAGESERVE_ROUTE_BAD;
    } else if (pageserve_begins(target, PAGESERVE_OWN_FILES)) {
        place = pageserve_file_place(driver, (webhead_bytes){.bytes = target.bytes + front, .len = target.len - front});
    } else {
        place.route = pageserve_other_route(target);
    }
    return place;
}

static bool pageserve_is_page(const char *address, size_t len) {
    const webhead_bytes whole = {.bytes = (const unsigned char *)address, .len = len};
    return pageserve_path_route(pageserve_path_part(whole)) == PAGESERVE_ROUTE_SHELL;
}

bool pageserve_query_read(webhead_bytes query, pageserve_target *target) {
    if (!pageserve_target_read(query, target) || !pageserve_is_page(target->address, target->address_len)) return false;
    return target->from_len == 0 || pageserve_is_page(target->from, target->from_len);
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

enum { TEXT_ROOM = 64, DECIMAL_BASE = 10, DIGITS_ROOM = 12 };

typedef struct fuzz_text {
    char bytes[TEXT_ROOM];
    size_t len;
} fuzz_text;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add(fuzz_text *text, const char *more) {
    size_t len = strlen(more);
    require(text->len + len < TEXT_ROOM);
    memcpy(text->bytes + text->len, more, len);
    text->len += len;
}

static void add_number(fuzz_text *text, uint32_t value) {
    char digits[DIGITS_ROOM];
    size_t start = DIGITS_ROOM - 1u;
    uint32_t rest = value;
    digits[start] = '\0';
    do {
        start--;
        digits[start] = "0123456789"[rest % DECIMAL_BASE];
        rest /= DECIMAL_BASE;
    } while (rest != 0);
    add(text, &digits[start]);
}

static fuzz_text rendered(const media_path *path) {
    fuzz_text text = {.len = 0};
    add(&text, "/media");
    if (path->route == MEDIA_ROUTE_SCRIPT) add(&text, "/app.js");
    if (path->route == MEDIA_ROUTE_OPEN) add(&text, "/open");
    if (path->route == MEDIA_ROUTE_EXPORT) add(&text, "/export");
    if (path->route >= MEDIA_ROUTE_PART) {
        add(&text, "/");
        add_number(&text, path->number);
    }
    if (path->route == MEDIA_ROUTE_DONE) add(&text, "/done");
    if (path->route == MEDIA_ROUTE_ORIGINAL) add(&text, "/original");
    if (path->route == MEDIA_ROUTE_PART) {
        add(&text, "/");
        add_number(&text, path->part);
    }
    return text;
}

static void check_found(const uint8_t *data, size_t size, const media_path *path) {
    fuzz_text text = rendered(path);
    require(path->route <= MEDIA_ROUTE_ORIGINAL);
    require(text.len == size && memcmp(text.bytes, data, size) == 0);
    require(path->part < MEDIA_PARTS_MAX);
    require(path->route < MEDIA_ROUTE_PART || path->number >= 1);
    require(path->route == MEDIA_ROUTE_PART || path->part == 0);
    require(path->route >= MEDIA_ROUTE_PART || path->number == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    media_path path;
    media_route route = media_path_parse(data, size, &path);
    require(route == path.route);
    if (route == MEDIA_ROUTE_NONE) {
        require(path.number == 0 && path.part == 0);
        return 0;
    }
    check_found(data, size, &path);
    return 0;
}

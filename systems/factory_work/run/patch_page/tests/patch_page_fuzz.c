#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/patch_page/patch_page.h"

enum { ROOM_BYTES = 4096, ROOM_ROWS = 40, WIDTH_SPREAD = 100, PATCH_MOST = 65536, FIRST_SHOWN = 0x20 };

static char page_room[ROOM_BYTES + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_number(const char *row) {
    size_t place = 1;
    require(row[place] == ' ');
    while (row[place] == ' ') place++;
    while (row[place] >= '0' && row[place] <= '9') place++;
    require(place > 2u);
}

static void check_rows(core_str_t text, uint32_t rows, uint32_t width) {
    size_t from = 0;
    uint32_t seen = 0;
    while (from < text.len) {
        const char *end = memchr(text.ptr + from, '\n', text.len - from);
        require(end != NULL && end > text.ptr + from);
        require(strchr("+- #", text.ptr[from]) != NULL);
        check_number(text.ptr + from);
        require((size_t)(end - (text.ptr + from)) <= width);
        from = (size_t)(end - text.ptr) + 1u;
        seen++;
    }
    require(seen == rows);
}

static void check_bytes(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        require(byte == '\n' || (byte >= FIRST_SHOWN && byte != 0x7Fu));
    }
}

static uint32_t check_part(core_str_t patch, uint32_t part, uint32_t width) {
    const patch_page_ask ask = {.part = part, .width = width, .bytes = ROOM_BYTES, .rows = ROOM_ROWS};
    core_buf_t text;
    patch_page page;
    (void)core_buf_init(&text, page_room, sizeof page_room);
    page = patch_page_write(&text, patch, &ask);
    require(!core_buf_overflow(&text));
    require(page.rows <= ROOM_ROWS && (part < page.parts) == (page.rows > 0u));
    check_rows(core_buf_str(&text), page.rows, width);
    check_bytes(core_buf_str(&text));
    return page.parts;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t patch;
    uint32_t parts;
    uint32_t width;
    if (size == 0u || size > PATCH_MOST) return 0;
    width = PATCH_PAGE_WIDTH_MIN + data[0] % WIDTH_SPREAD;
    patch = (core_str_t){(const char *)data + 1, size - 1u};
    parts = check_part(patch, 0, width);
    if (parts > 1u) require(check_part(patch, parts - 1u, width) == parts);
    require(check_part(patch, parts, width) == parts);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/rootpages/rootpages.h"
#include "lib/fmt/url/url.h"

enum { ROOT_PAGES_FUZZ_TEXTS = 10, ROOT_PAGES_FUZZ_BYTES = 8192 };

static char root_pages_fuzz_room[ROOT_PAGES_FUZZ_BYTES + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void root_pages_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void root_pages_fuzz_split(size_t len, core_str_t *texts) {
    size_t start = 0;
    uint32_t found = 0;
    for (size_t index = 0; index <= len && found < ROOT_PAGES_FUZZ_TEXTS; index++) {
        if (index < len && root_pages_fuzz_room[index] != '\n') continue;
        texts[found] = (core_str_t){root_pages_fuzz_room + start, index - start};
        start = index + 1u;
        found++;
    }
}

static void root_pages_fuzz_plain(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        root_pages_fuzz_require(text.ptr[index] > ' ' && text.ptr[index] < 0x7F);
        root_pages_fuzz_require(text.ptr[index] != '"' && text.ptr[index] != '\'');
    }
}

static void root_pages_fuzz_host(core_str_t address) {
    for (size_t index = 8; index < address.len && memchr("/?#", address.ptr[index], 3) == NULL; index++) root_pages_fuzz_require(address.ptr[index] != '@');
}

static uint8_t root_pages_fuzz_need(core_str_t name) {
    return core_str_eq(name, core_str_from_cstr("owner")) ? 1 : ROOT_PAGE_NEED_NONE;
}

static void root_pages_fuzz_choice(core_str_t blocks) {
    root_pages_choice choice = root_pages_chosen(blocks);
    root_pages_fuzz_require(choice != ROOT_PAGES_SWITCHED || core_str_eq(blocks, core_str_from_cstr("on")));
}

static bool root_pages_fuzz_links(core_str_t text) {
    bool needs = true;
    uint32_t seen = 0;
    uint32_t good = 0;
    size_t turns = 0;
    root_pages_part part = {.place = 0};
    while (root_pages_link_next(&text, &seen, &part)) {
        root_pages_fuzz_require(++turns <= ROOT_PAGES_FUZZ_BYTES + 1u);
        needs = needs && (!part.has_need || root_pages_fuzz_need(part.need) != ROOT_PAGE_NEED_NONE);
        if (!part.good) continue;
        good++;
        root_pages_fuzz_require(part.name < ROOT_PAGE_LINKS && part.address.len <= ROOT_PAGE_LINK_BYTES);
        root_pages_fuzz_require(core_str_starts_with(part.address, core_str_from_cstr("https://")));
        root_pages_fuzz_plain(part.address);
        root_pages_fuzz_host(part.address);
        root_pages_fuzz_require(http_url_opens(part.address));
    }
    root_pages_fuzz_require(good <= ROOT_PAGE_LINKS);
    return needs;
}

static void root_pages_fuzz_passed(const root_pages_lines *lines, const root_pages_verdict *verdict) {
    root_pages_fuzz_require(verdict->port >= 1024 && verdict->port != 8080);
    root_pages_fuzz_require(lines->origin.len > 8 && lines->origin.len <= ROOT_PAGES_ORIGIN_BYTES);
    root_pages_fuzz_require(core_str_starts_with(lines->origin, core_str_from_cstr("https://")));
    root_pages_fuzz_require(lines->origin.ptr[lines->origin.len - 1u] != '/');
    root_pages_fuzz_require(lines->audience.len == 64);
    root_pages_fuzz_plain(lines->origin);
    root_pages_fuzz_host(lines->origin);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < ROOT_PAGES_FUZZ_BYTES ? size : ROOT_PAGES_FUZZ_BYTES;
    static core_str_t texts[ROOT_PAGES_FUZZ_TEXTS];
    static root_pages_around around = {.issuer = {"https://issuer.example", 22}, .ports = {8080, 0, 0, 0}};
    root_pages_lines lines;
    root_pages_verdict verdict;
    memset(texts, 0, sizeof texts);
    if (len > 0) memcpy(root_pages_fuzz_room, data, len);
    root_pages_fuzz_split(len, texts);
    lines = (root_pages_lines){.port = texts[0], .origin = texts[1], .audience = texts[2], .links = texts[3], .note = texts[4], .viewer = texts[5],
                               .blocks = texts[6]};
    verdict = root_pages_judge(&lines, &around);
    if (verdict.problem == NULL) root_pages_fuzz_passed(&lines, &verdict);
    root_pages_fuzz_require(root_pages_fuzz_links(lines.links) == root_pages_needs_known(lines.links, root_pages_fuzz_need));
    root_pages_fuzz_choice(lines.blocks);
    if (root_pages_note_sound(lines.note)) root_pages_fuzz_require(lines.note.len <= ROOT_PAGE_NOTE_BYTES);
    if (root_pages_viewer_sound(lines.viewer, texts[7], texts[8], texts[9])) {
        root_pages_fuzz_require(lines.viewer.len == ROOT_PAGES_VIEWER_BYTES);
        root_pages_fuzz_require(!core_str_eq(lines.viewer, texts[7]) && !core_str_eq(lines.viewer, texts[8]) &&
                                !core_str_eq(lines.viewer, texts[9]));
    }
    return 0;
}

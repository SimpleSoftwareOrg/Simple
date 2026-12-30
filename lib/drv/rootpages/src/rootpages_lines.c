#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/url/url.h"

enum {
    ROOT_PAGES_PORT_LEAST = 1024,
    ROOT_PAGES_PORT_DIGITS = 5,
    ROOT_PAGES_AUDIENCE_SIGNS = 64,
    ROOT_PAGES_CLIENT_SIGNS = 32,
    ROOT_PAGES_FIRST_SIGN = 0x20,
    ROOT_PAGES_LAST_SIGN = 0x7E
};

const char *const root_pages_link_names[ROOT_PAGE_LINKS] = {"keys", "staff", "shift_sheet", "site", "store"};

const char root_pages_room[] = "its room is missing, too small or not aligned";
const char root_pages_need[] = "PAGE_LINKS asks for a need that is not known";

static const char CLIENT_END[] = ".access";

static const char TOGETHER[] = "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together";
static const char BAD_PORT[] = "PAGE_PORT is used by another part of this server or is no port";
static const char BAD_ORIGIN[] = "PAGE_ORIGIN must be https and an address of its own";
static const char BAD_AUDIENCE[] = "PAGE_AUDIENCE must be the audience of the page's own sign-in";
static const char NO_ISSUER[] = "it needs a sign-in with ACCESS_ISSUER";

static bool root_pages_port_of(core_str_t text, uint16_t *port) {
    uint64_t value = 0;
    if (text.len == 0 || text.len > ROOT_PAGES_PORT_DIGITS || text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &value) || value < ROOT_PAGES_PORT_LEAST || value > UINT16_MAX) return false;
    *port = value & UINT16_MAX;
    return true;
}

static bool root_pages_port_good(core_str_t text, const root_pages_around *around, uint16_t *port) {
    if (!root_pages_port_of(text, port)) return false;
    for (uint32_t index = 0; index < ROOT_PAGES_OTHER_PORTS; index++) {
        if (around->ports[index] == *port) return false;
    }
    return true;
}

static bool root_pages_origin_good(core_str_t origin, const root_pages_around *around) {
    core_str_t host = {NULL, 0};
    if (origin.len > ROOT_PAGES_ORIGIN_BYTES || !keyset_issuer_host(origin, &host)) return false;
    for (uint32_t index = 0; index < ROOT_PAGES_OTHER_ORIGINS; index++) {
        if (core_str_eq(around->origins[index], origin)) return false;
    }
    return true;
}

static bool root_pages_small_hex(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        const unsigned char sign = (unsigned char)text.ptr[index];
        if ((sign < '0' || sign > '9') && (sign < 'a' || sign > 'f')) return false;
    }
    return true;
}

static bool root_pages_audience_good(core_str_t audience, const root_pages_around *around) {
    if (audience.len != ROOT_PAGES_AUDIENCE_SIGNS || !root_pages_small_hex(audience)) return false;
    for (uint32_t index = 0; index < ROOT_PAGES_OTHER_AUDIENCES; index++) {
        if (core_str_eq(around->audiences[index], audience)) return false;
    }
    return true;
}

root_pages_verdict root_pages_judge(const root_pages_lines *lines, const root_pages_around *around) {
    root_pages_verdict verdict = {.problem = NULL, .port = 0};
    if (lines->port.ptr == NULL || lines->origin.ptr == NULL || lines->audience.ptr == NULL) {
        verdict.problem = TOGETHER;
    } else if (!root_pages_port_good(lines->port, around, &verdict.port)) {
        verdict.problem = BAD_PORT;
    } else if (!root_pages_origin_good(lines->origin, around)) {
        verdict.problem = BAD_ORIGIN;
    } else if (!root_pages_audience_good(lines->audience, around)) {
        verdict.problem = BAD_AUDIENCE;
    } else if (around->issuer.len == 0) {
        verdict.problem = NO_ISSUER;
    }
    return verdict;
}

static bool root_pages_printable(core_str_t text, unsigned char least) {
    for (size_t index = 0; index < text.len; index++) {
        const unsigned char sign = (unsigned char)text.ptr[index];
        if (sign < least || sign > ROOT_PAGES_LAST_SIGN) return false;
    }
    return true;
}

static bool root_pages_unquoted(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '"' || text.ptr[index] == '\'' || text.ptr[index] == '`' || text.ptr[index] == '\\') return false;
    }
    return true;
}

static bool root_pages_address_good(core_str_t address) {
    return address.len <= ROOT_PAGE_LINK_BYTES && http_url_opens(address) && root_pages_unquoted(address);
}

static bool root_pages_only_origin(core_str_t address) {
    core_str_t scheme;
    core_str_t host;
    if (!core_str_split_once(address, core_str_from_cstr("://"), &scheme, &host)) return false;
    for (size_t index = 0; index < host.len; index++) {
        if (host.ptr[index] == '/' || host.ptr[index] == '?' || host.ptr[index] == '#') return false;
    }
    return host.len > 0;
}

static void root_pages_address_judge(core_str_t name, root_pages_part *part) {
    part->needs_origin = core_str_eq(name, core_str_from_cstr("store")) && !root_pages_only_origin(part->address);
    part->good = !part->needs_origin && root_pages_address_good(part->address);
}

static uint32_t root_pages_name_of(core_str_t name) {
    uint32_t found = 0;
    while (found < ROOT_PAGE_LINKS && !core_str_eq(name, core_str_from_cstr(root_pages_link_names[found]))) found++;
    return found;
}

static void root_pages_need_split(core_str_t *name, root_pages_part *part) {
    core_str_t whole = *name;
    part->has_need = core_str_split_once(whole, core_str_from_cstr(":"), name, &part->need);
    if (!part->has_need) *name = whole;
}

bool root_pages_link_next(core_str_t *rest, uint32_t *seen, root_pages_part *part) {
    core_str_t text;
    core_str_t tail = {NULL, 0};
    core_str_t name = {NULL, 0};
    if (rest->ptr == NULL) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr(";"), &text, &tail)) {
        text = *rest;
        tail = (core_str_t){NULL, 0};
    }
    *rest = tail;
    *part = (root_pages_part){.place = part->place + 1u, .name = ROOT_PAGE_LINKS};
    if (!core_str_split_once(text, core_str_from_cstr("="), &name, &part->address)) return true;
    root_pages_need_split(&name, part);
    part->name = root_pages_name_of(name);
    if (part->name == ROOT_PAGE_LINKS || (*seen & (1u << part->name)) != 0) return true;
    root_pages_address_judge(name, part);
    if (part->good) *seen |= 1u << part->name;
    return true;
}

bool root_pages_needs_known(core_str_t links, uint8_t (*need_of)(core_str_t name)) {
    root_pages_part part = {.place = 0};
    uint32_t seen = 0;
    while (root_pages_link_next(&links, &seen, &part)) {
        if (part.has_need && (need_of == NULL || need_of(part.need) == ROOT_PAGE_NEED_NONE)) return false;
    }
    return true;
}

root_pages_choice root_pages_chosen(core_str_t blocks) {
    if (blocks.ptr == NULL || core_str_eq(blocks, core_str_from_cstr("off"))) return ROOT_PAGES_FIRST;
    return core_str_eq(blocks, core_str_from_cstr("on")) ? ROOT_PAGES_SWITCHED : ROOT_PAGES_UNCLEAR;
}

bool root_pages_note_sound(core_str_t note) {
    if (note.ptr == NULL || note.len == 0 || note.len > ROOT_PAGE_NOTE_BYTES) return false;
    return root_pages_printable(note, ROOT_PAGES_FIRST_SIGN);
}

bool root_pages_viewer_sound(core_str_t viewer, core_str_t reader, core_str_t desk, core_str_t inbox) {
    core_str_t name = {.ptr = viewer.ptr, .len = ROOT_PAGES_CLIENT_SIGNS};
    core_str_t end;
    if (viewer.ptr == NULL || viewer.len != ROOT_PAGES_VIEWER_BYTES) return false;
    if (core_str_eq(viewer, reader) || core_str_eq(viewer, desk) || core_str_eq(viewer, inbox)) return false;
    end = (core_str_t){.ptr = viewer.ptr + name.len, .len = viewer.len - name.len};
    return root_pages_small_hex(name) && core_str_eq(end, core_str_from_cstr(CLIENT_END));
}

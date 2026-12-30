#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

typedef struct pagetree_role_entry {
    const char *name;
    pagetree_role role;
} pagetree_role_entry;

static const pagetree_role_entry pagetree_role_entries[PAGETREE_ROLE_COUNT] = {
    {"entry", PAGETREE_ROLE_ENTRY},
    {"password", PAGETREE_ROLE_PASSWORD},
    {"button", PAGETREE_ROLE_BUTTON},
    {"link", PAGETREE_ROLE_LINK},
    {"check", PAGETREE_ROLE_CHECK},
    {"radio", PAGETREE_ROLE_RADIO},
    {"combo", PAGETREE_ROLE_COMBO},
    {"option", PAGETREE_ROLE_OPTION},
    {"heading", PAGETREE_ROLE_HEADING},
    {"text", PAGETREE_ROLE_TEXT},
    {"image", PAGETREE_ROLE_IMAGE},
    {"frame", PAGETREE_ROLE_FRAME},
    {"alert", PAGETREE_ROLE_ALERT},
    {"other", PAGETREE_ROLE_OTHER},
    {"dialog", PAGETREE_ROLE_DIALOG}
};

bool pagetree_lookup_role(core_str_t text, pagetree_role *role_out) {
    for (size_t index = 0u; index < (size_t)PAGETREE_ROLE_COUNT; index++) {
        core_str_t candidate = core_str_from_cstr(pagetree_role_entries[index].name);
        if (core_str_eq(text, candidate)) {
            *role_out = pagetree_role_entries[index].role;
            return true;
        }
    }
    return false;
}

static bool pagetree_is_ascii(core_str_t raw) {
    for (size_t index = 0u; index < raw.len; index++) {
        if ((unsigned char)raw.ptr[index] > CORE_ASCII_DELETE) {
            return false;
        }
    }
    return true;
}

uint32_t pagetree_name_marks(core_str_t raw) {
    uint32_t marks = raw.len > (size_t)PAGETREE_NAME_MAX ? (uint32_t)PAGETREE_NAME_OVERLONG : 0u;
    if (desknames_hides(raw)) {
        marks |= (uint32_t)PAGETREE_NAME_HIDDEN;
    }
    if (!pagetree_is_ascii(raw)) {
        marks |= (uint32_t)PAGETREE_NAME_NON_ASCII;
    }
    if (desknames_mixes(raw)) {
        marks |= (uint32_t)PAGETREE_NAME_MIXED;
    }
    return marks;
}

void pagetree_store_name(pagetree_item *item, core_str_t raw, uint32_t flags) {
    uint32_t stored_len = 0u;
    item->name_flags = flags;
    if ((flags & (uint32_t)PAGETREE_NAME_OVERLONG) != 0u || !pagetree_size_to_u32(raw.len, &stored_len)) {
        item->name_len = 0u;
        return;
    }
    if (stored_len > 0u) {
        memcpy(item->name, raw.ptr, raw.len);
    }
    item->name_len = stored_len;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/target/pageserve_target.h"

enum {
    TARGET_WIDE_LEAST = 200,
    TARGET_WIDE_MOST = 9999,
    TARGET_LINE_LEAST = 6,
    TARGET_LINE_MOST = 80,
    TARGET_WEIGHTS_LEAST = 3,
    TARGET_HOLDS = 2,
    TARGET_SURFACE_BYTES = 16,
    TARGET_STAMP_BYTES = 16,
    TARGET_CAPABILITY_BYTES = 4096,
    TARGET_EMOJI_BYTES = 16,
    TARGET_EMOJI_BIT = 65536,
    TARGET_VISIBLE_LOW = 0x21,
    TARGET_VISIBLE_HIGH = 0x7E,
    TARGET_DECIMAL = 10,
    TARGET_NEEDED = 7
};

typedef bool (*pageserve_target_reader)(webhead_bytes value, pageserve_target *target);

typedef struct pageserve_target_name {
    const char *name;
    pageserve_target_reader read;
} pageserve_target_name;

static bool pageserve_part(webhead_bytes *rest, unsigned char sign, webhead_bytes *part) {
    size_t end = 0;
    if (rest->bytes == NULL) return false;
    while (end < rest->len && rest->bytes[end] != sign) end++;
    *part = (webhead_bytes){.bytes = rest->bytes, .len = end};
    if (end == rest->len) {
        *rest = (webhead_bytes){.bytes = NULL, .len = 0};
    } else {
        *rest = (webhead_bytes){.bytes = rest->bytes + end + 1u, .len = rest->len - end - 1u};
    }
    return true;
}

static bool pageserve_digits(webhead_bytes text, uint32_t most, uint32_t *number) {
    uint32_t total = 0;
    if (text.len == 0 || (text.len > 1 && text.bytes[0] == '0')) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint32_t code = text.bytes[index];
        if (code < '0' || code > '9') return false;
        total = total * TARGET_DECIMAL + code - '0';
        if (total > most) return false;
    }
    *number = total;
    return true;
}

static bool pageserve_alphanumeric(unsigned char code) {
    return (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z');
}

static bool pageserve_value_signs(webhead_bytes value) {
    static const char others[] = "/_.,?=-";
    for (size_t index = 0; index < value.len; index++) {
        unsigned char code = value.bytes[index];
        if (!pageserve_alphanumeric(code) && memchr(others, code, sizeof others - 1u) == NULL) return false;
    }
    return true;
}

static bool pageserve_address_read(webhead_bytes value, char *room, size_t *len) {
    if (value.len > PAGESERVE_AT_BYTES || !pageserve_value_signs(value)) return false;
    memcpy(room, value.bytes, value.len);
    *len = value.len;
    return true;
}

static bool pageserve_read_at(webhead_bytes value, pageserve_target *target) {
    return pageserve_address_read(value, target->address, &target->address_len);
}

static bool pageserve_read_from(webhead_bytes value, pageserve_target *target) {
    return value.len == 0 || pageserve_address_read(value, target->from, &target->from_len);
}

static bool pageserve_read_wide(webhead_bytes value, pageserve_target *target) {
    uint32_t number = 0;
    if (!pageserve_digits(value, TARGET_WIDE_MOST, &number) || number < TARGET_WIDE_LEAST || number > UINT16_MAX) return false;
    target->wide = number & UINT16_MAX;
    return true;
}

static bool pageserve_read_line(webhead_bytes value, pageserve_target *target) {
    uint32_t number = 0;
    if (!pageserve_digits(value, TARGET_LINE_MOST, &number) || number < TARGET_LINE_LEAST || number > UINT8_MAX) return false;
    target->line = number & UINT8_MAX;
    return true;
}

static bool pageserve_read_ground(webhead_bytes value, pageserve_target *target) {
    uint32_t number = 0;
    if (!pageserve_digits(value, 1, &number)) return false;
    target->ground = number == 1;
    return true;
}

static bool pageserve_hex_sound(webhead_bytes hex, size_t signs) {
    if (hex.len != signs) return false;
    for (size_t index = 0; index < hex.len; index++) {
        unsigned char code = hex.bytes[index];
        if ((code < '0' || code > '9') && (code < 'a' || code > 'f')) return false;
    }
    return true;
}

static bool pageserve_surface_sound(webhead_bytes surface) {
    if (surface.len == 0 || surface.len > TARGET_SURFACE_BYTES) return false;
    for (size_t index = 0; index < surface.len; index++) {
        if (!pageserve_alphanumeric(surface.bytes[index])) return false;
    }
    return true;
}

static bool pageserve_hold_sound(webhead_bytes entry) {
    static const uint32_t most[] = {PAGESERVE_HOLD_COMPONENTS, PAGESERVE_HOLD_VALUES, PAGESERVE_HOLD_BYTES, PAGESERVE_HOLD_SETTINGS};
    webhead_bytes rest = entry;
    webhead_bytes part;
    uint32_t number = 0;
    if (!pageserve_part(&rest, '.', &part) || !pageserve_surface_sound(part)) return false;
    if (!pageserve_part(&rest, '.', &part) || !pageserve_hex_sound(part, TARGET_STAMP_BYTES)) return false;
    for (size_t index = 0; index < sizeof most / sizeof most[0]; index++) {
        if (index == TARGET_WEIGHTS_LEAST && rest.bytes == NULL) break;
        if (!pageserve_part(&rest, '.', &part) || !pageserve_digits(part, most[index], &number)) return false;
    }
    return rest.bytes == NULL;
}

static bool pageserve_read_holds(webhead_bytes value, pageserve_target *target) {
    webhead_bytes rest = value;
    webhead_bytes entry;
    uint32_t count = 0;
    if (value.len == 0) return true;
    if (value.len > sizeof target->holds) return false;
    while (pageserve_part(&rest, ',', &entry)) {
        if (count >= TARGET_HOLDS || !pageserve_hold_sound(entry)) return false;
        count++;
    }
    memcpy(target->holds, value.bytes, value.len);
    target->holds_len = value.len;
    return true;
}

static bool pageserve_was_new(webhead_bytes value, webhead_bytes number) {
    size_t here = (size_t)(number.bytes - value.bytes);
    for (size_t earlier = 0; earlier < here; earlier += PAGESERVE_WAS_SIGNS + 1u) {
        if (memcmp(value.bytes + earlier, number.bytes, PAGESERVE_WAS_SIGNS) == 0) return false;
    }
    return true;
}

static bool pageserve_read_was(webhead_bytes value, pageserve_target *target) {
    webhead_bytes rest = value;
    webhead_bytes part;
    uint32_t count = 0;
    if (value.len == 0 || value.len >= sizeof target->was) return false;
    while (pageserve_part(&rest, '.', &part)) {
        if (count >= PAGESERVE_WAS_MOST || !pageserve_hex_sound(part, PAGESERVE_WAS_SIGNS) || !pageserve_was_new(value, part)) return false;
        count++;
    }
    memcpy(target->was, value.bytes, value.len);
    target->was_len = value.len;
    return true;
}

static bool pageserve_trouble_new(const pageserve_target *target, uint32_t code) {
    for (uint32_t index = 0; index < target->trouble_count; index++) {
        if (target->troubles[index] == code) return false;
    }
    return code > 0;
}

static bool pageserve_read_trouble(webhead_bytes value, pageserve_target *target) {
    webhead_bytes rest = value;
    webhead_bytes part;
    uint32_t code = 0;
    while (pageserve_part(&rest, ',', &part)) {
        if (!pageserve_digits(part, PAGESERVE_TROUBLES, &code) || !pageserve_trouble_new(target, code) || code > UINT8_MAX) return false;
        target->troubles[target->trouble_count] = code & UINT8_MAX;
        target->trouble_count++;
    }
    return true;
}

static bool pageserve_visible(webhead_bytes value, size_t most) {
    if (value.len > most) return false;
    for (size_t index = 0; index < value.len; index++) {
        if (value.bytes[index] < TARGET_VISIBLE_LOW || value.bytes[index] > TARGET_VISIBLE_HIGH) return false;
    }
    return true;
}

static bool pageserve_read_emoji(webhead_bytes value, pageserve_target *target, bool first) {
    if (!pageserve_visible(value, TARGET_EMOJI_BYTES)) return false;
    target->emoji = first && webhead_equal(value, core_str_from_cstr("1"));
    return true;
}

static bool pageserve_read_charts(webhead_bytes value, pageserve_target *target) {
    target->charts = webhead_equal(value, core_str_from_cstr("1"));
    return target->charts;
}

static bool pageserve_read_capability(webhead_bytes value, pageserve_target *target) {
    (void)target;
    return pageserve_visible(value, TARGET_CAPABILITY_BYTES);
}

static bool pageserve_read_again(webhead_bytes value, pageserve_target *target) {
    (void)target;
    return webhead_equal(value, core_str_from_cstr("1"));
}

static bool pageserve_read_ahead(webhead_bytes value, pageserve_target *target) {
    target->ahead = webhead_equal(value, core_str_from_cstr("1"));
    return target->ahead;
}

static const pageserve_target_name TARGET_NAMES[] = {
    {"at", pageserve_read_at},           {"wide", pageserve_read_wide},   {"line", pageserve_read_line},
    {"from", pageserve_read_from},       {"ground", pageserve_read_ground}, {"holds", pageserve_read_holds},
    {"trouble", pageserve_read_trouble}, {"a2uiRendererCapabilities", pageserve_read_capability},
    {"was", pageserve_read_was},         {"charts", pageserve_read_charts},   {"again", pageserve_read_again},
    {"ahead", pageserve_read_ahead}};

static bool pageserve_name_read(webhead_bytes name, webhead_bytes value, pageserve_target *target, uint32_t *seen) {
    if (webhead_equal(name, core_str_from_cstr("emoji"))) {
        bool first = (*seen & TARGET_EMOJI_BIT) == 0;
        *seen |= TARGET_EMOJI_BIT;
        return pageserve_read_emoji(value, target, first);
    }
    for (uint32_t index = 0; index < sizeof TARGET_NAMES / sizeof TARGET_NAMES[0]; index++) {
        uint32_t bit = 1u << index;
        if (!webhead_equal(name, core_str_from_cstr(TARGET_NAMES[index].name))) continue;
        if ((*seen & bit) != 0) return false;
        *seen |= bit;
        return TARGET_NAMES[index].read(value, target);
    }
    return false;
}

bool pageserve_target_read(webhead_bytes query, pageserve_target *target) {
    webhead_bytes rest = query;
    webhead_bytes pair;
    uint32_t seen = 0;
    memset(target, 0, sizeof *target);
    while (pageserve_part(&rest, '&', &pair)) {
        webhead_bytes name;
        if (!pageserve_part(&pair, '=', &name) || pair.bytes == NULL) return false;
        if (!pageserve_name_read(name, pair, target, &seen)) return false;
    }
    return (seen & TARGET_NEEDED) == TARGET_NEEDED;
}

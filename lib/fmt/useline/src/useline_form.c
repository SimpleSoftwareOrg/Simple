#include "lib/fmt/useline/src/useline_form.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"

static const char *const browsers[] = {"other", "chrome", "edge", "firefox", "safari", "samsung", "none"};
static const char *const platforms[] = {"other", "android", "ios", "linux", "macos", "windows"};
static const char *const brands[] = {"other", "apple", "google", "huawei", "motorola", "nokia",
                                     "oneplus", "oppo", "samsung", "sony", "vivo", "xiaomi"};

enum {
    BROWSER_LAST = sizeof browsers / sizeof browsers[0] - 1,
    PLATFORM_LAST = sizeof platforms / sizeof platforms[0] - 1,
    BRAND_LAST = sizeof brands / sizeof brands[0] - 1
};

enum { NIBBLE_BITS = 4, NIBBLE_MASK = 15 };

static const useline_field begins[] = {
    {offsetof(useline_line, browser), USELINE_BROWSER, false, 0, BROWSER_LAST},
    {offsetof(useline_line, browser_version), USELINE_DECIMAL, false, 0, USELINE_VERSION_MOST},
    {offsetof(useline_line, platform), USELINE_PLATFORM, false, 0, PLATFORM_LAST},
    {offsetof(useline_line, width_tens), USELINE_DECIMAL, false, 0, USELINE_TENS_MOST},
    {offsetof(useline_line, height_tens), USELINE_DECIMAL, false, 0, USELINE_TENS_MOST},
    {offsetof(useline_line, brand), USELINE_BRAND, true, 0, BRAND_LAST},
};

static const useline_field ends[] = {
    {offsetof(useline_line, length_s), USELINE_DECIMAL, false, 0, USELINE_LENGTH_MOST_S},
};

static const useline_field shown[] = {
    {offsetof(useline_line, order), USELINE_DECIMAL, false, 1, USELINE_ORDER_MOST},
    {offsetof(useline_line, screen), USELINE_HASH, false, 0, UINT32_MAX},
    {offsetof(useline_line, element), USELINE_HASH, true, 0, UINT32_MAX},
};

static const useline_field ghost[] = {
    {offsetof(useline_line, order), USELINE_DECIMAL, false, 1, USELINE_ORDER_MOST},
    {offsetof(useline_line, what), USELINE_DECIMAL, false, 1, USELINE_GHOSTS},
    {offsetof(useline_line, screen), USELINE_HASH, false, 0, UINT32_MAX},
    {offsetof(useline_line, element), USELINE_HASH, true, 0, UINT32_MAX},
};

static const useline_field form_left[] = {
    {offsetof(useline_line, order), USELINE_DECIMAL, false, 1, USELINE_ORDER_MOST},
    {offsetof(useline_line, touched), USELINE_DECIMAL, false, 0, USELINE_TOUCHED_MOST},
    {offsetof(useline_line, screen), USELINE_HASH, false, 0, UINT32_MAX},
    {offsetof(useline_line, element), USELINE_HASH, true, 0, UINT32_MAX},
};

static const useline_field tap[] = {
    {offsetof(useline_line, order), USELINE_DECIMAL, false, 1, UINT32_MAX},
    {offsetof(useline_line, reacted_us), USELINE_DECIMAL, true, 0, USELINE_TAP_MOST_US},
    {offsetof(useline_line, sent_us), USELINE_DECIMAL, true, 0, USELINE_TAP_MOST_US},
    {offsetof(useline_line, answered_us), USELINE_DECIMAL, true, 0, USELINE_TAP_MOST_US},
    {offsetof(useline_line, drawn_us), USELINE_DECIMAL, true, 0, USELINE_TAP_MOST_US},
    {offsetof(useline_line, what), USELINE_DECIMAL, false, 1, USELINE_RESULTS},
    {offsetof(useline_line, screen), USELINE_HASH, false, 0, UINT32_MAX},
    {offsetof(useline_line, element), USELINE_HASH, true, 0, UINT32_MAX},
};

static const useline_shape shapes[USELINE_KINDS] = {
    [USELINE_BEGINS] = {'b', sizeof begins / sizeof begins[0], begins},
    [USELINE_ENDS] = {'e', sizeof ends / sizeof ends[0], ends},
    [USELINE_SEEN] = {'s', sizeof shown / sizeof shown[0], shown},
    [USELINE_USED] = {'u', sizeof shown / sizeof shown[0], shown},
    [USELINE_GHOST] = {'g', sizeof ghost / sizeof ghost[0], ghost},
    [USELINE_FORM_LEFT] = {'l', sizeof form_left / sizeof form_left[0], form_left},
    [USELINE_TAP] = {'t', sizeof tap / sizeof tap[0], tap},
};

const useline_shape *useline_shape_of(useline_kind kind) {
    return kind < USELINE_KINDS ? &shapes[kind] : NULL;
}

const char *useline_word(useline_look_of look, int64_t place) {
    if (look == USELINE_BROWSER) return place >= 0 && place <= BROWSER_LAST ? browsers[place] : NULL;
    if (look == USELINE_PLATFORM) return place >= 0 && place <= PLATFORM_LAST ? platforms[place] : NULL;
    return place >= 0 && place <= BRAND_LAST ? brands[place] : NULL;
}

const char *useline_brand(int64_t brand) {
    const char *word = useline_word(USELINE_BRAND, brand);
    return word != NULL ? word : "";
}

bool useline_value_ok(const useline_field *field, int64_t value) {
    if (value == USELINE_NONE) return field->may_miss;
    return value >= field->low && value <= field->high;
}

bool useline_hex_read(core_str_t text, size_t signs, uint64_t *value) {
    uint64_t number = 0;
    if (text.len != signs) return false;
    for (size_t index = 0; index < signs; index++) {
        int nibble = core_parse_hex_nibble(text.ptr[index]);
        if (nibble < 0 || core_ascii_lower(text.ptr[index]) != text.ptr[index]) return false;
        number = number << NIBBLE_BITS | (uint64_t)nibble;
    }
    *value = number;
    return true;
}

void useline_hex_write(core_buf_t *into, size_t signs, uint64_t value) {
    static const char digits[] = "0123456789abcdef";
    for (size_t left = signs; left > 0; left--) core_buf_put_char(into, digits[value >> (NIBBLE_BITS * (left - 1)) & NIBBLE_MASK]);
}

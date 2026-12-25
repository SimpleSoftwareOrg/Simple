#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/useline/useline.h"
#include "lib/fmt/useline/useline_good.h"
#include "lib/fmt/useline/useline_names.h"

enum { FUZZ_TEXT_ROOM = 1024 };

static char fuzz_out[FUZZ_TEXT_ROOM];
static char fuzz_changed[FUZZ_TEXT_ROOM];
static useline_line fuzz_line;
static useline_line fuzz_zero_line;
static useline_list fuzz_list;
static useline_list fuzz_zero_list;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void useline_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool useline_fuzz_in_words(core_str_t text, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(text, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static bool useline_fuzz_is_lower_hex(core_str_t text, size_t length) {
    if (text.len != length) return false;
    for (size_t index = 0; index < length; index++) {
        char sign = text.ptr[index];
        bool digit = sign >= '0' && sign <= '9';
        bool letter = sign >= 'a' && sign <= 'f';
        if (!digit && !letter) return false;
    }
    return true;
}

static bool useline_fuzz_is_decimal(core_str_t text) {
    if (text.len == 0) return false;
    if (text.len > 1 && text.ptr[0] == '0') return false;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] < '0' || text.ptr[index] > '9') return false;
    }
    return true;
}

static bool useline_fuzz_field_ok(core_str_t text) {
    static const char *const letters[] = {"b", "e", "s", "u", "g", "l", "t"};
    static const char *const browsers[] = {"other", "chrome", "edge", "firefox", "safari", "samsung", "none"};
    static const char *const platforms[] = {"other", "android", "ios", "linux", "macos", "windows"};
    static const char *const brands[] = {"other", "apple", "google", "huawei", "motorola", "nokia",
                                         "oneplus", "oppo", "samsung", "sony", "vivo", "xiaomi"};
    if (core_str_eq(text, core_str_from_cstr("-"))) return true;
    if (useline_fuzz_is_decimal(text)) return true;
    if (useline_fuzz_is_lower_hex(text, 8) || useline_fuzz_is_lower_hex(text, 16)) return true;
    if (useline_fuzz_in_words(text, letters, sizeof letters / sizeof letters[0])) return true;
    if (useline_fuzz_in_words(text, browsers, sizeof browsers / sizeof browsers[0])) return true;
    if (useline_fuzz_in_words(text, platforms, sizeof platforms / sizeof platforms[0])) return true;
    return useline_fuzz_in_words(text, brands, sizeof brands / sizeof brands[0]);
}

static void useline_fuzz_check_line(core_str_t input) {
    core_buf_t into;
    core_str_t rest = input;
    core_str_t part = {NULL, 0};
    memset(&fuzz_line, 0x5A, sizeof fuzz_line);
    if (useline_read(input, &fuzz_line) != USELINE_GOOD) {
        useline_fuzz_require(memcmp(&fuzz_line, &fuzz_zero_line, sizeof fuzz_line) == 0);
        return;
    }
    useline_fuzz_require(core_buf_init(&into, fuzz_out, sizeof fuzz_out));
    useline_fuzz_require(useline_write(&into, &fuzz_line));
    useline_fuzz_require(core_str_eq(core_buf_str(&into), input));
    while (core_str_split_once(rest, core_str_from_cstr("\t"), &part, &rest)) {
        useline_fuzz_require(useline_fuzz_field_ok(part));
    }
    useline_fuzz_require(useline_fuzz_field_ok(part));
}

static void useline_fuzz_check_list(core_str_t input) {
    memset(&fuzz_list, 0x5A, sizeof fuzz_list);
    if (useline_list_read(&fuzz_list, input).fault != USELINE_LIST_GOOD) {
        useline_fuzz_require(memcmp(&fuzz_list, &fuzz_zero_list, sizeof fuzz_list) == 0);
        return;
    }
    for (uint32_t screen_index = 0; screen_index < fuzz_list.screen_count; screen_index++) {
        const useline_screen *screen = &fuzz_list.screens[screen_index];
        for (uint32_t offset = 0; offset < screen->count; offset++) {
            const useline_element *element = &fuzz_list.elements[screen->first + offset];
            useline_line probe = {.kind = USELINE_SEEN, .screen = screen->number, .element = element->number};
            useline_names found = useline_look(&fuzz_list, &probe);
            useline_fuzz_require(found.others == 0);
            useline_fuzz_require(core_str_eq(found.screen, core_str_from_cstr(screen->name)));
            useline_fuzz_require(core_str_eq(found.element, core_str_from_cstr(element->name)));
        }
    }
}

static core_str_t useline_fuzz_mutate(core_str_t base, core_str_t edits) {
    size_t length = base.len < sizeof fuzz_changed ? base.len : sizeof fuzz_changed;
    memcpy(fuzz_changed, base.ptr, length);
    if (length == 0) return (core_str_t){fuzz_changed, 0};
    for (size_t index = 0; index + 1 < edits.len; index += 2) {
        size_t place = (unsigned char)edits.ptr[index] % length;
        fuzz_changed[place] = edits.ptr[index + 1];
    }
    return (core_str_t){fuzz_changed, length};
}

static core_str_t useline_fuzz_pick_good(uint8_t selector) {
    core_str_t rest = core_str_from_cstr((const char *)useline_good);
    core_str_t line = {NULL, 0};
    uint32_t wanted = selector % 25u;
    for (uint32_t index = 0; index <= wanted; index++) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
    }
    return line;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    uint32_t mode = data[0] & 3u;
    core_str_t rest = {(const char *)(data + 1), size - 1};
    if (mode == 0) {
        useline_fuzz_check_line(rest);
    } else if (mode == 1 && rest.len > 0) {
        core_str_t base = useline_fuzz_pick_good((uint8_t)rest.ptr[0]);
        core_str_t edits = {rest.ptr + 1, rest.len - 1};
        useline_fuzz_check_line(useline_fuzz_mutate(base, edits));
    } else if (mode == 2) {
        useline_fuzz_check_list(rest);
    } else {
        core_str_t base = core_str_from_cstr((const char *)useline_example_names);
        useline_fuzz_check_list(useline_fuzz_mutate(base, rest));
    }
    return 0;
}

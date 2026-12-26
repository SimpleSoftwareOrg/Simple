#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/screenframe/screenframe.h"

enum { BUNDLE_FILES = 4, BUNDLE_LINE = SCREENFRAME_BUNDLE_NAME + 1, BUNDLE_GAP = 2, BUNDLE_HALF = 4, BUNDLE_LOW = 15 };

static const char *const bundle_files[BUNDLE_FILES] = {"jui.wasm", "protocol.wasm", "fonts/fonts.json", "catalogs/site.json"};

static size_t bundle_line_end(core_str_t sums, size_t place) {
    while (place < sums.len && sums.ptr[place] != '\n') place++;
    return place;
}

static bool bundle_is_hash(const char *letters) {
    for (size_t index = 0; index < SCREENFRAME_BUNDLE_NAME; index++) {
        unsigned char letter = (unsigned char)letters[index];
        bool digit = letter >= '0' && letter <= '9';
        if (!digit && (letter < 'a' || letter > 'f')) return false;
    }
    return true;
}

static bool bundle_names(core_str_t line, const char *file) {
    size_t head = SCREENFRAME_BUNDLE_NAME + BUNDLE_GAP;
    if (line.len <= head || line.ptr[SCREENFRAME_BUNDLE_NAME] != ' ' || line.ptr[SCREENFRAME_BUNDLE_NAME + 1] != ' ') return false;
    return core_str_eq((core_str_t){.ptr = line.ptr + head, .len = line.len - head}, core_str_from_cstr(file));
}

static bool bundle_find(core_str_t sums, const char *file, char *hash) {
    uint32_t found = 0;
    for (size_t place = 0; place < sums.len;) {
        size_t end = bundle_line_end(sums, place);
        core_str_t line = {.ptr = sums.ptr + place, .len = end - place};
        if (bundle_names(line, file)) {
            memcpy(hash, line.ptr, SCREENFRAME_BUNDLE_NAME);
            found++;
        }
        place = end + 1;
    }
    return found == 1 && bundle_is_hash(hash);
}

bool screenframe_bundle_read(screenframe_bundle *bundle, core_str_t sums) {
    static const char digits[] = "0123456789abcdef";
    char lines[BUNDLE_FILES * BUNDLE_LINE];
    uint8_t hash[SHA256_BYTES];
    *bundle = (screenframe_bundle){0};
    for (size_t index = 0; index < BUNDLE_FILES; index++) {
        char *line = lines + index * BUNDLE_LINE;
        if (!bundle_find(sums, bundle_files[index], line)) return false;
        line[SCREENFRAME_BUNDLE_NAME] = '\n';
    }
    if (!sha256_of(lines, sizeof lines, hash)) return false;
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        bundle->name[2 * index] = digits[hash[index] >> BUNDLE_HALF];
        bundle->name[2 * index + 1] = digits[hash[index] & BUNDLE_LOW];
    }
    return true;
}

bool screenframe_bundle_is(const screenframe_bundle *bundle, core_str_t told) {
    core_str_t own = {.ptr = bundle->name, .len = SCREENFRAME_BUNDLE_NAME};
    return bundle->name[0] != '\0' && core_str_eq(own, told);
}

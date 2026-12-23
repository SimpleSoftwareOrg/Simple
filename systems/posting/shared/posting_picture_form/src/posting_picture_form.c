#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

#include <stddef.h>
#include <string.h>


static const char FORM_SCHEME[] = "https://";

static size_t form_until(core_str_t address, size_t from, const char *stops) {
    size_t index = from;
    while (index < address.len && (address.ptr[index] == '\0' || strchr(stops, address.ptr[index]) == NULL)) index++;
    return index;
}

static bool form_ends_in(core_str_t path, const char *lower, const char *upper) {
    size_t width = strlen(lower);
    if (path.len < width) return false;
    for (size_t index = 0; index < width; index++) {
        char letter = path.ptr[path.len - width + index];
        if (letter != lower[index] && letter != upper[index]) return false;
    }
    return true;
}

bool posting_picture_form_is_jpeg(core_str_t address) {
    size_t scheme = sizeof FORM_SCHEME - 1u;
    size_t start;
    core_str_t path;
    if (address.ptr == NULL || address.len < scheme || memcmp(address.ptr, FORM_SCHEME, scheme) != 0) return false;
    start = form_until(address, scheme, "/?#");
    path = (core_str_t){.ptr = address.ptr + start, .len = form_until(address, start, "?#") - start};
    return form_ends_in(path, ".jpeg", ".JPEG") || form_ends_in(path, ".jpg", ".JPG");
}

uint8_t posting_picture_form_check(const posting_picture_form_rule *rule, core_str_t address) {
    if (rule->service != POSTING_PICTURE_FORM_SERVICE) return POSTING_PICTURE_FORM_OK;
    if (rule->formats != 0 && (rule->formats & POSTING_PICTURE_FORM_FORMATS) == 0) {
        return POSTING_PICTURE_FORM_SETTING;
    }
    return posting_picture_form_is_jpeg(address) ? POSTING_PICTURE_FORM_OK : POSTING_PICTURE_FORM_ENDING;
}

const char *posting_picture_form_words(uint8_t why) {
    if (why == POSTING_PICTURE_FORM_ENDING) {
        return "this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post ends otherwise";
    }
    if (why == POSTING_PICTURE_FORM_SETTING) {
        return "this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out";
    }
    return NULL;
}

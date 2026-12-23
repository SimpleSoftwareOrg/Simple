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

static core_str_t form_path(core_str_t address) {
    size_t scheme = sizeof FORM_SCHEME - 1u;
    size_t start;
    if (address.ptr == NULL || address.len < scheme || memcmp(address.ptr, FORM_SCHEME, scheme) != 0) return (core_str_t){NULL, 0};
    start = form_until(address, scheme, "/?#");
    return (core_str_t){.ptr = address.ptr + start, .len = form_until(address, start, "?#") - start};
}

bool posting_picture_form_is_jpeg(core_str_t address) {
    core_str_t path = form_path(address);
    return form_ends_in(path, ".jpeg", ".JPEG") || form_ends_in(path, ".jpg", ".JPG");
}

static uint8_t form_viber(const posting_picture_form_rule *rule, core_str_t address) {
    if (rule->formats != 0 && (rule->formats & POSTING_PICTURE_FORM_FORMATS) == 0) return POSTING_PICTURE_FORM_SETTING;
    return posting_picture_form_is_jpeg(address) ? POSTING_PICTURE_FORM_OK : POSTING_PICTURE_FORM_ENDING;
}

typedef struct form_ending {
    const char *lower;
    const char *upper;
    uint8_t format;
} form_ending;

static uint8_t form_of_path(core_str_t path) {
    static const form_ending endings[] = {
        {".jpg", ".JPG", POSTING_PICTURE_FORM_JPEG},   {".jpeg", ".JPEG", POSTING_PICTURE_FORM_JPEG}, {".png", ".PNG", POSTING_PICTURE_FORM_PNG},
        {".webp", ".WEBP", POSTING_PICTURE_FORM_WEBP}, {".gif", ".GIF", POSTING_PICTURE_FORM_GIF},    {".bmp", ".BMP", POSTING_PICTURE_FORM_BMP},
        {".tif", ".TIF", POSTING_PICTURE_FORM_TIFF},   {".tiff", ".TIFF", POSTING_PICTURE_FORM_TIFF}, {".avif", ".AVIF", POSTING_PICTURE_FORM_AVIF},
        {".heic", ".HEIC", POSTING_PICTURE_FORM_HEIC}, {".heif", ".HEIF", POSTING_PICTURE_FORM_HEIC}, {".svg", ".SVG", POSTING_PICTURE_FORM_SVG}
    };
    for (size_t index = 0; index < sizeof endings / sizeof endings[0]; index++) {
        if (form_ends_in(path, endings[index].lower, endings[index].upper)) return endings[index].format;
    }
    return POSTING_PICTURE_FORM_NO_FORMAT;
}

static uint32_t form_takes(uint8_t service) {
    switch (service) {
    case POSTING_PICTURE_FORM_TELEGRAM: return POSTING_PICTURE_FORM_TELEGRAM_TAKES;
    case POSTING_PICTURE_FORM_GOOGLE: return POSTING_PICTURE_FORM_GOOGLE_TAKES;
    case POSTING_PICTURE_FORM_FACEBOOK: return POSTING_PICTURE_FORM_FACEBOOK_TAKES;
    case POSTING_PICTURE_FORM_INSTAGRAM: return POSTING_PICTURE_FORM_INSTAGRAM_TAKES;
    default: return 0;
    }
}

_Static_assert(POSTING_PICTURE_FORM_INSTAGRAM * POSTING_PICTURE_FORM_NOT_LISTED + POSTING_PICTURE_FORM_LAST <= UINT8_MAX, "a reason fits one byte");

static uint8_t form_listed(uint8_t service, core_str_t path) {
    uint32_t takes = form_takes(service);
    uint8_t format = form_of_path(path);
    uint32_t cause = (uint32_t)service * (uint32_t)POSTING_PICTURE_FORM_NOT_LISTED + format;
    uint8_t why;
    if (takes == 0) return POSTING_PICTURE_FORM_OK;
    if (format == POSTING_PICTURE_FORM_NO_FORMAT) return POSTING_PICTURE_FORM_UNKNOWN;
    if ((takes >> format & 1u) != 0) return POSTING_PICTURE_FORM_OK;
    memcpy(&why, &cause, sizeof why);
    return why;
}

uint8_t posting_picture_form_check(const posting_picture_form_rule *rule, core_str_t address) {
    if (rule->service == POSTING_PICTURE_FORM_SERVICE) return form_viber(rule, address);
    return rule->converted != 0 ? POSTING_PICTURE_FORM_OK : form_listed(rule->service, form_path(address));
}

static const char *const SERVICE_WORDS[POSTING_PICTURE_FORM_INSTAGRAM + 1] = {
    [POSTING_PICTURE_FORM_TELEGRAM] = "Telegram does not take ", [POSTING_PICTURE_FORM_GOOGLE] = "Google does not take ",
    [POSTING_PICTURE_FORM_FACEBOOK] = "Facebook does not take ", [POSTING_PICTURE_FORM_INSTAGRAM] = "Instagram does not take "
};

static const char *const FORMAT_WORDS[POSTING_PICTURE_FORM_LAST + 1] = {
    [POSTING_PICTURE_FORM_PNG] = "PNG pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_WEBP] = "WebP pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_GIF] = "GIF pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_BMP] = "BMP pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_TIFF] = "TIFF pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_AVIF] = "AVIF pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_HEIC] = "HEIC pictures, and a picture of this post is one",
    [POSTING_PICTURE_FORM_SVG] = "SVG pictures, and a picture of this post is one"
};

static posting_picture_form_text form_not_listed_words(uint8_t why) {
    uint32_t service = why / (uint32_t)POSTING_PICTURE_FORM_NOT_LISTED;
    uint32_t format = why % (uint32_t)POSTING_PICTURE_FORM_NOT_LISTED;
    if (service > POSTING_PICTURE_FORM_INSTAGRAM || format > POSTING_PICTURE_FORM_LAST) return (posting_picture_form_text){NULL, NULL};
    if (SERVICE_WORDS[service] == NULL || FORMAT_WORDS[format] == NULL) return (posting_picture_form_text){NULL, NULL};
    return (posting_picture_form_text){SERVICE_WORDS[service], FORMAT_WORDS[format]};
}

posting_picture_form_text posting_picture_form_words(uint8_t why) {
    if (why == POSTING_PICTURE_FORM_ENDING) {
        return (posting_picture_form_text){"this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post"
                                           " ends otherwise", ""};
    }
    if (why == POSTING_PICTURE_FORM_SETTING) {
        return (posting_picture_form_text){"this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out", ""};
    }
    return form_not_listed_words(why);
}

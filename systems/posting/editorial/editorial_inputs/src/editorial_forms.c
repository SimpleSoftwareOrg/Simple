#include "lib/base/core/parse.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"

#include <string.h>

static bool editorial_forms_zero(const char *text, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (text[index] != 0) return false;
    }
    return true;
}

static bool editorial_forms_letter(unsigned char letter) {
    return letter >= 'a' && letter <= 'z';
}

static bool editorial_forms_variant_char(unsigned char letter) {
    return editorial_forms_letter(letter) || (letter >= '0' && letter <= '9') || letter == '-';
}

static bool editorial_forms_variant(const char variant[EDITORIAL_FORM_VARIANT_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_FORM_VARIANT_BYTES && editorial_forms_variant_char((unsigned char)variant[used])) used++;
    return used > 0 && editorial_forms_zero(variant + used, EDITORIAL_FORM_VARIANT_BYTES - used);
}

static bool editorial_forms_variants(const editorial_route_form_set *form) {
    size_t used = (size_t)form->variant_count * EDITORIAL_FORM_VARIANT_BYTES;
    if (form->variant_count > EDITORIAL_FORM_VARIANTS_MAX) return false;
    for (size_t offset = 0; offset < used; offset += EDITORIAL_FORM_VARIANT_BYTES) {
        if (!editorial_forms_variant(form->variants + offset)) return false;
    }
    return editorial_forms_zero(form->variants + used, EDITORIAL_FORM_VARIANTS_BYTES - used);
}

static bool editorial_forms_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    if (editorial_forms_zero(lang, EDITORIAL_LANG_BYTES)) return true;
    return editorial_forms_letter((unsigned char)lang[0]) && editorial_forms_letter((unsigned char)lang[1]);
}

static bool editorial_forms_removed(const editorial_route_form_set *form) {
    bool numbers = form->parts == 0 && form->date_style == 0 && form->image_max == 0 && form->variant_count == 0 &&
                   form->text_max_chars == 0;
    return numbers && editorial_forms_zero(form->lang_two, EDITORIAL_LANG_BYTES) &&
           editorial_forms_zero(form->variants, EDITORIAL_FORM_VARIANTS_BYTES);
}

static bool editorial_forms_settings(const editorial_route_form_set *form) {
    bool numbers = form->parts <= EDITORIAL_FORM_PARTS_ALL && form->date_style <= EDITORIAL_FORM_DATE_LONG &&
                   form->image_max <= EDITORIAL_FORM_IMAGES_MAX && form->text_max_chars <= EDITORIAL_FORM_TEXT_MAX_CHARS;
    return numbers && editorial_forms_lang(form->lang_two) && editorial_forms_variants(form);
}

bool editorial_route_form_valid(const editorial_route_form_set *form) {
    if (form == NULL || form->enabled > 1) return false;
    if (form->route_id < 1 || form->route_id > EDITORIAL_FORM_ROUTES_MAX) return false;
    if (form->channel < 1 || form->channel > EDITORIAL_FORM_CHANNELS_MAX) return false;
    return form->enabled == 0 ? editorial_forms_removed(form) : editorial_forms_settings(form);
}

static bool editorial_forms_prefix_char(unsigned char letter) {
    return core_ascii_visible(letter) && letter != '?' && letter != '#';
}

static bool editorial_forms_prefix_text(const char *prefix, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (!editorial_forms_prefix_char((unsigned char)prefix[index])) return false;
        if (index > 0 && prefix[index] == '.' && prefix[index - 1] == '.') return false;
    }
    return true;
}

static bool editorial_forms_folder(const char *prefix, size_t length) {
    if (length == 0 || prefix[0] == '/' || prefix[length - 1] != '/') return false;
    return editorial_forms_prefix_text(prefix, length);
}

static size_t editorial_forms_star(const char *prefix, size_t length) {
    size_t star = 0;
    while (star < length && prefix[star] != '*') star++;
    return star;
}

static bool editorial_forms_starred(const char *prefix, size_t length) {
    size_t star = editorial_forms_star(prefix, length);
    const char *ending = prefix + star;
    if (!editorial_forms_folder(prefix, star)) return false;
    if (length - star == sizeof "*.jpeg" - 1u) return memcmp(ending, "*.jpeg", length - star) == 0;
    return length - star == sizeof "*.jpg" - 1u && memcmp(ending, "*.jpg", length - star) == 0;
}

bool editorial_image_prefix_valid(const char *prefix, size_t length) {
    if (length == 0) return true;
    if (prefix == NULL || length > EDITORIAL_IMAGE_PREFIX_MAX) return false;
    return editorial_forms_folder(prefix, length) || editorial_forms_starred(prefix, length);
}

bool editorial_image_prefix_settable(const char *prefix, size_t length) {
    if (!editorial_image_prefix_valid(prefix, length)) return false;
    return length == 0 || editorial_forms_star(prefix, length) == length || editorial_forms_starred(prefix, length);
}

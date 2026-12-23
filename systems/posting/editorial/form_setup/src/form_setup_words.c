#include <string.h>

#include "systems/posting/editorial/form_setup/form_setup_words.h"

enum { FORM_SETUP_PART_COUNT = 7, FORM_SETUP_DATE_PART = 1, FORM_SETUP_PRICES_BIT = 64, FORM_SETUP_VARIANT_BYTES = 32 };

static const char *const PART_WORDS[FORM_SETUP_PART_COUNT] = {"title",     "date",       "short text", "full text",
                                                              "line-up",   "dress code", "prices"};

static void form_setup_say(core_buf_t *dest, const char *text) {
    core_buf_put_str(dest, core_str_from_cstr(text));
}

static const char *form_setup_part_word(const posting_route_form *form, uint32_t index) {
    if (index != FORM_SETUP_DATE_PART) return PART_WORDS[index];
    return form->date_style == 0u ? "short date" : "long date";
}

static void form_setup_say_parts(core_buf_t *dest, const posting_route_form *form) {
    uint32_t said = 0u;
    for (uint32_t index = 0u; index < FORM_SETUP_PART_COUNT; index++) {
        if ((form->parts & (1u << index)) == 0u) continue;
        if (said > 0u) form_setup_say(dest, ", ");
        form_setup_say(dest, form_setup_part_word(form, index));
        said += 1u;
    }
    if (said == 0u) {
        form_setup_say(dest, "an empty text");
        return;
    }
    if ((form->parts & FORM_SETUP_PRICES_BIT) == 0u) form_setup_say(dest, ", no prices");
}

static void form_setup_say_lang(core_buf_t *dest, const char lang[POSTING_ROUTE_LANG_BYTES]) {
    if (memcmp(lang, "bg", POSTING_ROUTE_LANG_BYTES) == 0) form_setup_say(dest, "Bulgarian");
    else if (memcmp(lang, "en", POSTING_ROUTE_LANG_BYTES) == 0) form_setup_say(dest, "English");
    else core_buf_put(dest, lang, POSTING_ROUTE_LANG_BYTES);
}

static void form_setup_say_langs(core_buf_t *dest, const posting_route_form *form, const char *lang) {
    form_setup_say(dest, ", ");
    form_setup_say_lang(dest, lang);
    if (form->lang_two[0] == 0) return;
    form_setup_say(dest, " and ");
    form_setup_say_lang(dest, form->lang_two);
}

static void form_setup_say_variant(core_buf_t *dest, const posting_route_form *form, uint32_t index) {
    const char *name = form->variants + (size_t)index * FORM_SETUP_VARIANT_BYTES;
    const char *end = memchr(name, 0, FORM_SETUP_VARIANT_BYTES);
    size_t bytes = end == NULL ? FORM_SETUP_VARIANT_BYTES : (size_t)(end - name);
    core_buf_put(dest, name, bytes);
}

static void form_setup_say_order(core_buf_t *dest, const posting_route_form *form) {
    uint32_t count = form->variant_count;
    if (count == 0u || count > POSTING_ROUTE_VARIANTS_BYTES / FORM_SETUP_VARIANT_BYTES) return;
    form_setup_say(dest, count == 1u ? ", only " : ", ");
    for (uint32_t index = 0u; index < count; index++) {
        if (index > 0u) form_setup_say(dest, " before ");
        form_setup_say_variant(dest, form, index);
    }
}

static void form_setup_say_pictures(core_buf_t *dest, const posting_route_form *form) {
    if (form->image_max == 0u) {
        form_setup_say(dest, ", no pictures");
        return;
    }
    form_setup_say(dest, ", at most ");
    core_buf_put_u64(dest, form->image_max);
    form_setup_say(dest, form->image_max == 1u ? " picture" : " pictures");
    form_setup_say_order(dest, form);
}

void form_setup_words(core_buf_t *dest, const posting_route_form *form, const char lang[POSTING_ROUTE_LANG_BYTES]) {
    form_setup_say_parts(dest, form);
    form_setup_say_langs(dest, form, lang);
    if (form->text_max_chars > 0u) {
        form_setup_say(dest, ", text up to ");
        core_buf_put_u64(dest, form->text_max_chars);
        form_setup_say(dest, " characters");
    }
    form_setup_say_pictures(dest, form);
}

static void form_setup_say_count(core_buf_t *dest, uint32_t count, const char *one, const char *more) {
    if (count == 0u) return;
    core_buf_put_u64(dest, count);
    form_setup_say(dest, count == 1u ? one : more);
}

void form_setup_ahead_words(core_buf_t *dest, uint32_t fresh, uint32_t anew) {
    form_setup_say_count(dest, fresh, " new draft is written in the next seconds.\n",
                         " new drafts are written in the next seconds.\n");
    form_setup_say_count(dest, anew, " draft is written anew in the next seconds.\n",
                         " drafts are written anew in the next seconds.\n");
}

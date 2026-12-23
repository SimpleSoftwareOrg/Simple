#include <string.h>

#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

enum { FORM_SETUP_PART_NAMES = 7 };

static const char *const PART_NAMES[FORM_SETUP_PART_NAMES] = {"title",  "date",  "short", "full",
                                                              "lineup", "dress", "prices"};

static const char *const PARTS_TEXT =
    "Refused: parts must be a list of title, date, short, full, lineup, dress and prices, each at most once.\n";
static const char *const VARIANTS_TEXT =
    "Refused: variants must be a list of at most 4 different picture names of a-z, 0-9 and -, 32 bytes each.\n";

bool form_setup_only(const form_setup_run *run, const char *const *names, uint8_t count) {
    const json_value_t *root = run->args.root;
    for (size_t index = 0u; index < json_len(root); index++) {
        bool listed = false;
        for (uint8_t each = 0u; each < count; each++) {
            listed = listed || core_str_eq(json_key_at(root, index), core_str_from_cstr(names[each]));
        }
        if (!listed) return false;
    }
    return true;
}

form_setup_got form_setup_number(const form_setup_run *run, const form_setup_range *range, uint64_t *value) {
    const json_value_t *member = args_value(&run->args, range->name);
    uint64_t read = 0u;
    if (member == NULL) return FORM_SETUP_ABSENT;
    if (!json_get_u64(member, &read) || read < range->low || read > range->high) return FORM_SETUP_WRONG;
    *value = read;
    return FORM_SETUP_GIVEN;
}

static uint8_t form_setup_part_bit(core_str_t name) {
    for (uint32_t index = 0u; index < FORM_SETUP_PART_NAMES; index++) {
        if (!core_str_eq(name, core_str_from_cstr(PART_NAMES[index]))) continue;
        uint8_t bit = 0u;
        return posting_values_narrow_u8(1u << index, &bit) ? bit : 0u;
    }
    return 0u;
}

static const char *form_setup_parts(const form_setup_run *run, editorial_route_form_set *form) {
    const json_value_t *list = args_value(&run->args, "parts");
    if (json_type(list) != JSON_ARRAY) return PARTS_TEXT;
    for (size_t index = 0u; index < json_len(list); index++) {
        core_str_t name = {0};
        uint8_t bit;
        if (!json_get_str(json_at(list, index), &name)) return PARTS_TEXT;
        bit = form_setup_part_bit(name);
        if (bit == 0u || (form->parts & bit) != 0u || !posting_values_narrow_u8((uint32_t)form->parts | bit, &form->parts)) {
            return PARTS_TEXT;
        }
    }
    if (form->parts != 0u && (form->parts & (EDITORIAL_FORM_PART_TITLE | EDITORIAL_FORM_PART_DATE)) == 0u) {
        return "Refused: parts needs title or date: a draft needs the title or the date, otherwise a long text can leave "
               "nothing to post.\n";
    }
    return NULL;
}

static const char *form_setup_date_style(const form_setup_run *run, editorial_route_form_set *form) {
    const char *refusal = "Refused: date_style must be short or long.\n";
    core_str_t style = {0};
    if (!json_get_str(args_value(&run->args, "date_style"), &style)) return refusal;
    if (core_str_eq(style, core_str_from_cstr("short"))) form->date_style = EDITORIAL_FORM_DATE_SHORT;
    else if (core_str_eq(style, core_str_from_cstr("long"))) form->date_style = EDITORIAL_FORM_DATE_LONG;
    else return refusal;
    return NULL;
}

static bool form_setup_letter(unsigned char letter) {
    return letter >= 'a' && letter <= 'z';
}

static const char *form_setup_lang_two(const form_setup_run *run, editorial_route_form_set *form) {
    const json_value_t *member = args_value(&run->args, "lang_two");
    core_str_t lang = {0};
    if (member == NULL) return NULL;
    if (!json_get_str(member, &lang) || lang.len != EDITORIAL_LANG_BYTES || !form_setup_letter((unsigned char)lang.ptr[0]) ||
        !form_setup_letter((unsigned char)lang.ptr[1])) {
        return "Refused: lang_two must be two lowercase letters, such as en or bg.\n";
    }
    memcpy(form->lang_two, lang.ptr, EDITORIAL_LANG_BYTES);
    return NULL;
}

static const char *form_setup_numbers(const form_setup_run *run, editorial_route_form_set *form) {
    static const form_setup_range pictures = {"image_max", 0u, EDITORIAL_FORM_IMAGES_MAX};
    static const form_setup_range length = {"text_max_chars", 0u, EDITORIAL_FORM_TEXT_MAX_CHARS};
    uint64_t most = 0u;
    uint64_t chars = 0u;
    if (form_setup_number(run, &pictures, &most) != FORM_SETUP_GIVEN ||
        !posting_values_narrow_u8(most, &form->image_max)) {
        return "Refused: image_max must be 0..4.\n";
    }
    if (form_setup_number(run, &length, &chars) == FORM_SETUP_WRONG ||
        !posting_values_narrow_u16(chars, &form->text_max_chars)) {
        return "Refused: text_max_chars must be 0 (the channel's own) or up to 8192.\n";
    }
    return NULL;
}

static bool form_setup_name_char(unsigned char letter) {
    return form_setup_letter(letter) || (letter >= '0' && letter <= '9') || letter == '-';
}

static bool form_setup_name_ok(core_str_t name) {
    if (name.len < 1u || name.len > EDITORIAL_FORM_VARIANT_BYTES) return false;
    for (size_t index = 0u; index < name.len; index++) {
        if (!form_setup_name_char((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

static bool form_setup_named(const editorial_route_form_set *form, core_str_t name) {
    char wanted[EDITORIAL_FORM_VARIANT_BYTES] = {0};
    memcpy(wanted, name.ptr, name.len);
    for (uint32_t index = 0u; index < form->variant_count; index++) {
        const char *held = form->variants + (size_t)index * EDITORIAL_FORM_VARIANT_BYTES;
        if (memcmp(held, wanted, sizeof wanted) == 0) return true;
    }
    return false;
}

static bool form_setup_take_variant(editorial_route_form_set *form, const json_value_t *item) {
    core_str_t name = {0};
    if (!json_get_str(item, &name) || !form_setup_name_ok(name) || form_setup_named(form, name)) return false;
    memcpy(form->variants + (size_t)form->variant_count * EDITORIAL_FORM_VARIANT_BYTES, name.ptr, name.len);
    return posting_values_narrow_u8((uint32_t)form->variant_count + 1u, &form->variant_count);
}

static const char *form_setup_variants(const form_setup_run *run, editorial_route_form_set *form) {
    const json_value_t *list = args_value(&run->args, "variants");
    if (list == NULL) return NULL;
    if (json_type(list) != JSON_ARRAY || json_len(list) > EDITORIAL_FORM_VARIANTS_MAX) return VARIANTS_TEXT;
    for (size_t index = 0u; index < json_len(list); index++) {
        if (!form_setup_take_variant(form, json_at(list, index))) return VARIANTS_TEXT;
    }
    if (form->variant_count > 0u && form->image_max == 0u) return "Refused: variants need image_max above 0.\n";
    return NULL;
}

const char *form_setup_read_form(form_setup_run *run, editorial_route_form_set *form) {
    const char *refusal = form_setup_parts(run, form);
    if (refusal == NULL) refusal = form_setup_date_style(run, form);
    if (refusal == NULL) refusal = form_setup_lang_two(run, form);
    if (refusal == NULL) refusal = form_setup_numbers(run, form);
    if (refusal == NULL) refusal = form_setup_variants(run, form);
    return refusal;
}

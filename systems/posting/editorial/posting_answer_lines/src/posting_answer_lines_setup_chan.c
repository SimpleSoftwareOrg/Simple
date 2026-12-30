#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const args_field SETUP_FIELD_CHANNEL = {"channel", "Refused: channel is required (1..16).\n",
    "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1, EDITORIAL_CHANNELS_MAX};
static const args_field SETUP_FIELD_MODE = {"mode", "Refused: mode is required (1..3).\n",
    "Refused: mode must be 1..3.\n", "Refused: mode must be 1..3.\n", EDITORIAL_MODE_API, EDITORIAL_MODE_DESK};
static const args_field SETUP_FIELD_ENABLED = {"enabled", "Refused: enabled boolean is required.\n",
    "Refused: enabled must be boolean.\n", "Refused: enabled must be boolean.\n", 0, 0};
static const args_field SETUP_FIELD_LANG_COUNT = {"lang_count", "Refused: lang_count is required (1..4).\n",
    "Refused: lang_count must be 1..4.\n", "Refused: lang_count must be 1..4.\n", 1, EDITORIAL_LANGS_MAX};
static const args_field SETUP_FIELD_NAME = {"name", "Refused: name is required (a-z0-9_-, 1..32).\n",
    "Refused: name must be a string.\n", "Refused: name must be a-z0-9_-, 1..32.\n", 0, 0};
static const args_field SETUP_FIELD_ROUTE_ID = {"route_id", "Refused: route_id is required (1..64).\n",
    "Refused: route_id must be 1..64.\n", "Refused: route_id must be 1..64.\n", 1, EDITORIAL_ROUTES_MAX};
static const args_field SETUP_FIELD_BRAND = {"brand", "Refused: brand is required (0..8).\n",
    "Refused: brand must be 0..8.\n", "Refused: brand must be 0..8.\n", 0, EDITORIAL_BRANDS_MAX};
static const args_field SETUP_FIELD_KIND_MASK = {"kind_mask", "Refused: kind_mask is required (0..15).\n",
    "Refused: kind_mask must be 0..15.\n", "Refused: kind_mask must be 0..15.\n", 0, EDITORIAL_KIND_MASK_MAX};
static const args_field SETUP_FIELD_LANG = {"lang", "Refused: lang is required (2 lowercase ISO letters).\n",
    "Refused: lang must be 2 lowercase ISO letters.\n", "Refused: lang must be 2 lowercase ISO letters.\n", 0, 0};
static const args_field SETUP_FIELD_LEAD_S = {"lead_s", NULL,
    "Refused: lead_s must fit u32.\n", "Refused: lead_s must fit u32.\n", 0, UINT32_MAX};
static const args_field SETUP_FIELD_ROUTE_FLAGS = {"flags", NULL,
    "Refused: route flags must be 0..7.\n", "Refused: route flags must be 0..7.\n", 0, EDITORIAL_ROUTE_FLAGS_ALL};

static bool setup_opt_u32(args_reader *reader, const char *name, uint32_t *out) {
    args_field field = {name, NULL, "Refused: numeric limit must fit u32.\n", "Refused: numeric limit must fit u32.\n",
                        0, UINT32_MAX};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u32(val, out) : res == ARGS_ABSENT;
}

static bool setup_opt_u16(args_reader *reader, const char *name, uint16_t max_val, uint16_t *out) {
    args_field field = {name, NULL, "Refused: descriptor field out of range.\n",
                        "Refused: descriptor field out of range.\n", 0, max_val};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u16(val, out) : res == ARGS_ABSENT;
}

static bool setup_opt_u8(args_reader *reader, const char *name, uint8_t max_val, uint8_t *out) {
    args_field field = {name, NULL, "Refused: descriptor field out of range.\n",
                        "Refused: descriptor field out of range.\n", 0, max_val};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u8(val, out) : res == ARGS_ABSENT;
}

static bool setup_read_desc_u32s(args_reader *reader, editorial_channel_desc *item) {
    return setup_opt_u32(reader, "text_max_chars", &item->text_max_chars) &&
           setup_opt_u32(reader, "caption_max_chars", &item->caption_max_chars) &&
           setup_opt_u32(reader, "image_max_bytes", &item->image_max_bytes) &&
           setup_opt_u32(reader, "sched_min_s", &item->sched_min_s) &&
           setup_opt_u32(reader, "sched_max_s", &item->sched_max_s) &&
           setup_opt_u32(reader, "rate_per_day", &item->rate_per_day) &&
           setup_opt_u32(reader, "rate_per_hour", &item->rate_per_hour) &&
           setup_opt_u32(reader, "min_gap_s", &item->min_gap_s);
}

static bool setup_read_desc_u16s(args_reader *reader, editorial_channel_desc *item) {
    return setup_opt_u16(reader, "flags", EDITORIAL_CHAN_FLAGS_ALL, &item->flags) &&
           setup_opt_u16(reader, "media_formats", EDITORIAL_MEDIA_ALL, &item->media_formats) &&
           setup_opt_u16(reader, "title_max_chars", UINT16_MAX, &item->title_max_chars) &&
           setup_opt_u16(reader, "hashtag_max", UINT16_MAX, &item->hashtag_max) &&
           setup_opt_u16(reader, "image_min_width", UINT16_MAX, &item->image_min_width) &&
           setup_opt_u16(reader, "image_min_height", UINT16_MAX, &item->image_min_height) &&
           setup_opt_u16(reader, "aspect_min_x1000", UINT16_MAX, &item->aspect_min_x1000) &&
           setup_opt_u16(reader, "aspect_max_x1000", UINT16_MAX, &item->aspect_max_x1000) &&
           setup_opt_u16(reader, "aspect_pref_x1000", UINT16_MAX, &item->aspect_pref_x1000);
}

static bool setup_read_desc_langs(args_reader *reader, editorial_channel_desc *item) {
    const json_value_t *arr = args_value(reader, "langs");
    size_t count;
    if (arr == NULL || json_type(arr) != JSON_ARRAY) return false;
    count = json_len(arr);
    if (count < 1u || count > EDITORIAL_LANGS_MAX) return false;
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t lang = {0};
        if (!json_get_str(json_at(arr, idx), &lang) || !posting_values_valid_lang(lang)) return false;
        memcpy(item->langs + idx * EDITORIAL_LANG_BYTES, lang.ptr, EDITORIAL_LANG_BYTES);
    }
    return posting_values_narrow_u8(count, &item->lang_count);
}

static bool setup_read_desc_req(args_reader *reader, editorial_channel_desc *item, core_str_t *name) {
    args_field fld_oc = {"outcome_class", "Refused: outcome_class is required (0..4).\n",
                         "Refused: outcome_class must be 0..4.\n", "Refused: outcome_class must be 0..4.\n",
                         0, EDITORIAL_CLASS_DESK};
    args_field fld_sv = {"service", "Refused: service is required (0..8).\n",
                         "Refused: service must be 0..8.\n", "Refused: service must be 0..8.\n",
                         0, EDITORIAL_SERVICES_MAX};
    uint64_t ch_val = 0u, md_val = 0u, oc_val = 0u, sv_val = 0u;
    bool enabled = false;
    (void)args_u64(reader, &SETUP_FIELD_CHANNEL, &ch_val);
    (void)args_u64(reader, &SETUP_FIELD_MODE, &md_val);
    (void)args_u64(reader, &fld_oc, &oc_val);
    (void)args_u64(reader, &fld_sv, &sv_val);
    (void)args_bool(reader, &SETUP_FIELD_ENABLED, &enabled);
    (void)args_string(reader, &SETUP_FIELD_NAME, name);
    item->enabled = enabled ? 1u : 0u;
    return !args_failing(reader) && posting_values_narrow_u8(ch_val, &item->channel) &&
           posting_values_narrow_u8(md_val, &item->mode) && posting_values_narrow_u8(oc_val, &item->outcome_class) &&
           posting_values_narrow_u8(sv_val, &item->service);
}

bool posting_answer_lines_read_channel(args_reader *reader, editorial_channel_set *item, core_str_t *name) {
    uint64_t raw_ch = 0u, raw_mode = 0u, raw_lc = 0u;
    bool enabled = false;
    (void)args_u64(reader, &SETUP_FIELD_CHANNEL, &raw_ch);
    (void)args_u64(reader, &SETUP_FIELD_MODE, &raw_mode);
    (void)args_bool(reader, &SETUP_FIELD_ENABLED, &enabled);
    (void)args_u64(reader, &SETUP_FIELD_LANG_COUNT, &raw_lc);
    (void)args_string(reader, &SETUP_FIELD_NAME, name);
    item->enabled = enabled ? 1u : 0u;
    return !args_failing(reader) && posting_values_valid_name(*name) &&
           posting_values_narrow_u8(raw_ch, &item->channel) && posting_values_narrow_u8(raw_mode, &item->mode) &&
           posting_values_narrow_u8(raw_lc, &item->lang_count) && posting_values_narrow_u8(name->len, &item->name_bytes);
}

bool posting_answer_lines_read_desc(args_reader *reader, editorial_channel_desc *item, core_str_t *name) {
    return setup_read_desc_req(reader, item, name) && posting_values_valid_name(*name) &&
           setup_read_desc_u32s(reader, item) && setup_read_desc_u16s(reader, item) &&
           setup_opt_u8(reader, "image_rule", EDITORIAL_IMAGE_PATH, &item->image_rule) &&
           setup_opt_u8(reader, "image_min", EDITORIAL_DESC_IMAGES_MAX, &item->image_min) &&
           setup_opt_u8(reader, "image_max", EDITORIAL_DESC_IMAGES_MAX, &item->image_max) &&
           setup_read_desc_langs(reader, item) && !args_failing(reader);
}

const char *posting_answer_lines_setup_desc_limit_err(const editorial_channel_desc *item) {
    bool text_unl = (item->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0u;
    bool img_unl = (item->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) != 0u;
    if (text_unl && (item->text_max_chars != 0u || item->caption_max_chars != 0u)) {
        return "Refused: TEXT_UNLIMITED requires text and caption limits to be 0.\n";
    }
    if (img_unl && item->image_max != 0u) {
        return "Refused: IMAGE_UNLIMITED requires image_max to be 0.\n";
    }
    if (!img_unl && item->image_min > item->image_max) {
        return "Refused: image_min must not exceed image_max.\n";
    }
    return NULL;
}

bool posting_answer_lines_read_route(args_reader *reader, editorial_route_set *item) {
    uint64_t route_id = 0u, ch_val = 0u, br_val = 0u, km_val = 0u, lead = 0u, flags = 0u;
    bool enabled = false;
    core_str_t lang = {0};
    (void)args_u64(reader, &SETUP_FIELD_ROUTE_ID, &route_id);
    (void)args_u64(reader, &SETUP_FIELD_CHANNEL, &ch_val);
    (void)args_u64(reader, &SETUP_FIELD_BRAND, &br_val);
    (void)args_u64(reader, &SETUP_FIELD_KIND_MASK, &km_val);
    (void)args_bool(reader, &SETUP_FIELD_ENABLED, &enabled);
    (void)args_string(reader, &SETUP_FIELD_LANG, &lang);
    (void)args_u64(reader, &SETUP_FIELD_LEAD_S, &lead);
    (void)args_u64(reader, &SETUP_FIELD_ROUTE_FLAGS, &flags);
    if (args_failing(reader) || !posting_values_valid_lang(lang)) return false;
    item->enabled = enabled ? 1u : 0u;
    memcpy(item->lang, lang.ptr, EDITORIAL_LANG_BYTES);
    return posting_values_narrow_u16(route_id, &item->route_id) && posting_values_narrow_u8(ch_val, &item->channel) &&
           posting_values_narrow_u8(br_val, &item->brand) && posting_values_narrow_u8(km_val, &item->kind_mask) &&
           posting_values_narrow_u32(lead, &item->lead_s) && posting_values_narrow_u8(flags, &item->flags);
}

enum { ROUTE_ID_FIELDS = 2 };

static bool setup_parse_one_route_item(const json_value_t *obj, uint8_t *kind_out, core_str_t *val_out) {
    const json_value_t *kind_val, *str_val;
    uint64_t raw_kind = 0u;
    if (json_type(obj) != JSON_OBJECT || json_len(obj) != ROUTE_ID_FIELDS) return false;
    kind_val = json_obj_get(obj, core_str_from_cstr("kind"));
    str_val = json_obj_get(obj, core_str_from_cstr("value"));
    if (kind_val == NULL || str_val == NULL || !json_get_u64(kind_val, &raw_kind)) return false;
    if (raw_kind < 1u || raw_kind > EDITORIAL_ROUTE_ID_KIND_MAX) return false;
    if (!json_get_str(str_val, val_out) || !posting_values_valid_route_val(*val_out)) return false;
    return posting_values_narrow_u8(raw_kind, kind_out);
}

static void setup_store_rid_lens(editorial_route_ids_set *item, const uint8_t *lens) {
    uint8_t *const places[EDITORIAL_ROUTE_IDS_MAX] = {&item->len_0, &item->len_1, &item->len_2, &item->len_3};
    for (size_t index = 0u; index < EDITORIAL_ROUTE_IDS_MAX; index++) *places[index] = lens[index];
}

bool posting_answer_lines_setup_collect_route_ids(args_reader *reader, editorial_route_ids_set *item,
                                                  unsigned char *emit_buf, uint32_t *tail_len) {
    const json_value_t *arr = args_value(reader, "destinations");
    uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {0};
    size_t count;
    uint32_t offset = 0u;
    if (arr == NULL || json_type(arr) != JSON_ARRAY || json_len(arr) > EDITORIAL_ROUTE_IDS_MAX) return false;
    count = json_len(arr);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t val = {0};
        if (!setup_parse_one_route_item(json_at(arr, idx), &item->kinds[idx], &val)) return false;
        (void)posting_values_narrow_u8(val.len, &lens[idx]);
        memcpy(emit_buf + offset, val.ptr, val.len);
        offset += lens[idx];
    }
    setup_store_rid_lens(item, lens);
    *tail_len = offset;
    return posting_values_narrow_u8(count, &item->id_count);
}

static bool setup_is_id_text(core_str_t value, bool only_digits) {
    static const char digits[] = "0123456789";
    static const char others[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
    for (size_t idx = 0u; idx < value.len; idx++) {
        if (memchr(digits, value.ptr[idx], sizeof digits - 1u) != NULL) continue;
        if (only_digits || memchr(others, value.ptr[idx], sizeof others - 1u) == NULL) return false;
    }
    return true;
}

const char *posting_answer_lines_setup_id_refusal(uint8_t kind, core_str_t value) {
    if (kind == EDITORIAL_ROUTE_ID_PAGE && !setup_is_id_text(value, true)) {
        return "Refused: the page (kind 2) must be its number, digits only.\n";
    }
    if (kind != EDITORIAL_ROUTE_ID_ACCOUNT && kind != EDITORIAL_ROUTE_ID_LOCATION &&
        kind != EDITORIAL_ROUTE_ID_USER) return NULL;
    if (setup_is_id_text(value, false)) return NULL;
    if (kind == EDITORIAL_ROUTE_ID_ACCOUNT) {
        return "Refused: the account (kind 3) may hold only letters, digits, - and _.\n";
    }
    if (kind == EDITORIAL_ROUTE_ID_LOCATION) {
        return "Refused: the location (kind 4) may hold only letters, digits, - and _.\n";
    }
    return "Refused: the user (kind 7) may hold only letters, digits, - and _.\n";
}

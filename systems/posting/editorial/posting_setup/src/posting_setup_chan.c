#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/catalog/channels_notices.h"
#include "systems/posting/editorial/busy_words/busy_words.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"
#include "systems/posting/editorial/staff_chat/staff_chat.h"

static const char *const CHANNEL_KEYS[5] = {"channel", "mode", "enabled", "lang_count", "name"};
static const char *const ROUTE_KEYS[8] = {"route_id", "channel", "brand", "kind_mask", "enabled", "lang", "lead_s", "flags"};
static const char *const ROUTE_IDS_KEYS[3] = {"route_id", "channel", "destinations"};
static const char *const IMAGE_BASE_KEYS[1] = {"base_url"};
static const char *const DESC_KEYS_WITH_NAME[27] = {
    "channel", "mode", "outcome_class", "service", "enabled", "image_rule", "image_min", "image_max",
    "flags", "media_formats", "text_max_chars", "caption_max_chars", "image_max_bytes", "sched_min_s",
    "sched_max_s", "rate_per_day", "rate_per_hour", "min_gap_s", "title_max_chars", "hashtag_max",
    "image_min_width", "image_min_height", "aspect_min_x1000", "aspect_max_x1000", "aspect_pref_x1000", "langs", "name"};

static const args_field FIELD_CHANNEL = {"channel", "Refused: channel is required (1..16).\n",
    "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1, EDITORIAL_CHANNELS_MAX};
static const args_field FIELD_MODE = {"mode", "Refused: mode is required (1..3).\n",
    "Refused: mode must be 1..3.\n", "Refused: mode must be 1..3.\n", EDITORIAL_MODE_API, EDITORIAL_MODE_DESK};
static const args_field FIELD_ENABLED = {"enabled", "Refused: enabled boolean is required.\n",
    "Refused: enabled must be boolean.\n", "Refused: enabled must be boolean.\n", 0, 0};
static const args_field FIELD_LANG_COUNT = {"lang_count", "Refused: lang_count is required (1..4).\n",
    "Refused: lang_count must be 1..4.\n", "Refused: lang_count must be 1..4.\n", 1, EDITORIAL_LANGS_MAX};
static const args_field FIELD_NAME = {"name", "Refused: name is required (a-z0-9_-, 1..32).\n",
    "Refused: name must be a string.\n", "Refused: name must be a-z0-9_-, 1..32.\n", 0, 0};
static const args_field FIELD_ROUTE_ID = {"route_id", "Refused: route_id is required (1..64).\n",
    "Refused: route_id must be 1..64.\n", "Refused: route_id must be 1..64.\n", 1, EDITORIAL_ROUTES_MAX};
static const args_field FIELD_ROUTE_ID_OPT = {"route_id", "Refused: route_id is required (0..64).\n",
    "Refused: route_id must be 0..64.\n", "Refused: route_id must be 0..64.\n", 0, EDITORIAL_ROUTES_MAX};
static const args_field FIELD_BRAND = {"brand", "Refused: brand is required (0..8).\n",
    "Refused: brand must be 0..8.\n", "Refused: brand must be 0..8.\n", 0, EDITORIAL_BRANDS_MAX};
static const args_field FIELD_KIND_MASK = {"kind_mask", "Refused: kind_mask is required (0..15).\n",
    "Refused: kind_mask must be 0..15.\n", "Refused: kind_mask must be 0..15.\n", 0, EDITORIAL_KIND_MASK_MAX};
static const args_field FIELD_LANG = {"lang", "Refused: lang is required (2 lowercase ISO letters).\n",
    "Refused: lang must be 2 lowercase ISO letters.\n", "Refused: lang must be 2 lowercase ISO letters.\n", 0, 0};
static const args_field FIELD_LEAD_S = {"lead_s", NULL,
    "Refused: lead_s must fit u32.\n", "Refused: lead_s must fit u32.\n", 0, UINT32_MAX};
static const args_field FIELD_ROUTE_FLAGS = {"flags", NULL,
    "Refused: route flags must be 0..7.\n", "Refused: route flags must be 0..7.\n", 0, EDITORIAL_ROUTE_FLAGS_ALL};
static const args_field FIELD_BASE_URL = {"base_url", "Refused: base_url is required.\n",
    "Refused: base_url must be a string.\n", "Refused: base_url must be empty or https:// (9..256).\n", 0, 0};

static bool posting_setup_fail_chan(posting_setup_run *run, const char *msg) {
    posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS, msg);
    return false;
}

static void posting_setup_emit_chan_row(posting_setup_run *run, const editorial_channel_set *item, core_str_t name) {
    unsigned char *tail = posting_setup_emit_channel_set(run->out, item, item->name_bytes);
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated channel.\n"};
    const drafting_channel channel = {.channel = item->channel, .mode = item->mode, .enabled = item->enabled, .used = 1u};
    if (tail == NULL) return;
    memcpy(tail, name.ptr, item->name_bytes);
    ev_commit(run->out);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.channel = &channel});
}

static bool posting_setup_read_channel(args_reader *reader, editorial_channel_set *item, core_str_t *name) {
    uint64_t raw_ch = 0u, raw_mode = 0u, raw_lc = 0u;
    bool enabled = false;
    (void)args_u64(reader, &FIELD_CHANNEL, &raw_ch);
    (void)args_u64(reader, &FIELD_MODE, &raw_mode);
    (void)args_bool(reader, &FIELD_ENABLED, &enabled);
    (void)args_u64(reader, &FIELD_LANG_COUNT, &raw_lc);
    (void)args_string(reader, &FIELD_NAME, name);
    item->enabled = enabled ? 1u : 0u;
    return !args_failing(reader) && posting_values_valid_name(*name) &&
           posting_values_narrow_u8(raw_ch, &item->channel) && posting_values_narrow_u8(raw_mode, &item->mode) &&
           posting_values_narrow_u8(raw_lc, &item->lang_count) && posting_values_narrow_u8(name->len, &item->name_bytes);
}

void posting_setup_do_channel(posting_setup_run *run) {
    args_keys keys = {.names = CHANNEL_KEYS, .count = 5u};
    editorial_channel_set item = {0};
    core_str_t name = {0};
    (void)args_known(run->reader, &keys);
    if (!posting_setup_read_channel(run->reader, &item, &name)) {
        (void)posting_setup_fail_chan(run, "Refused: channel name must be 1 to 32 bytes of a-z, 0-9, _ or -.\n");
        return;
    }
    posting_setup_emit_chan_row(run, &item, name);
}

static bool posting_setup_opt_u32(args_reader *reader, const char *name, uint32_t *out) {
    args_field field = {name, NULL, "Refused: numeric limit must fit u32.\n", "Refused: numeric limit must fit u32.\n", 0, UINT32_MAX};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u32(val, out) : res == ARGS_ABSENT;
}

static bool posting_setup_opt_u16(args_reader *reader, const char *name, uint16_t max_val, uint16_t *out) {
    args_field field = {name, NULL, "Refused: descriptor field out of range.\n", "Refused: descriptor field out of range.\n", 0, max_val};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u16(val, out) : res == ARGS_ABSENT;
}

static bool posting_setup_opt_u8(args_reader *reader, const char *name, uint8_t max_val, uint8_t *out) {
    args_field field = {name, NULL, "Refused: descriptor field out of range.\n", "Refused: descriptor field out of range.\n", 0, max_val};
    uint64_t val = 0u;
    args_rc res = args_u64(reader, &field, &val);
    return res == ARGS_GIVEN ? posting_values_narrow_u8(val, out) : res == ARGS_ABSENT;
}

static bool posting_setup_read_desc_u32s(args_reader *reader, editorial_channel_desc *item) {
    return posting_setup_opt_u32(reader, "text_max_chars", &item->text_max_chars) &&
           posting_setup_opt_u32(reader, "caption_max_chars", &item->caption_max_chars) &&
           posting_setup_opt_u32(reader, "image_max_bytes", &item->image_max_bytes) &&
           posting_setup_opt_u32(reader, "sched_min_s", &item->sched_min_s) &&
           posting_setup_opt_u32(reader, "sched_max_s", &item->sched_max_s) &&
           posting_setup_opt_u32(reader, "rate_per_day", &item->rate_per_day) &&
           posting_setup_opt_u32(reader, "rate_per_hour", &item->rate_per_hour) &&
           posting_setup_opt_u32(reader, "min_gap_s", &item->min_gap_s);
}

static bool posting_setup_read_desc_u16s(args_reader *reader, editorial_channel_desc *item) {
    return posting_setup_opt_u16(reader, "flags", EDITORIAL_CHAN_FLAGS_ALL, &item->flags) &&
           posting_setup_opt_u16(reader, "media_formats", EDITORIAL_MEDIA_ALL, &item->media_formats) &&
           posting_setup_opt_u16(reader, "title_max_chars", UINT16_MAX, &item->title_max_chars) &&
           posting_setup_opt_u16(reader, "hashtag_max", UINT16_MAX, &item->hashtag_max) &&
           posting_setup_opt_u16(reader, "image_min_width", UINT16_MAX, &item->image_min_width) &&
           posting_setup_opt_u16(reader, "image_min_height", UINT16_MAX, &item->image_min_height) &&
           posting_setup_opt_u16(reader, "aspect_min_x1000", UINT16_MAX, &item->aspect_min_x1000) &&
           posting_setup_opt_u16(reader, "aspect_max_x1000", UINT16_MAX, &item->aspect_max_x1000) &&
           posting_setup_opt_u16(reader, "aspect_pref_x1000", UINT16_MAX, &item->aspect_pref_x1000);
}

static bool posting_setup_read_desc_langs(args_reader *reader, editorial_channel_desc *item) {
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

static bool posting_setup_check_desc_limits(const editorial_channel_desc *item, posting_setup_run *run) {
    bool text_unl = (item->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0u;
    bool img_unl = (item->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) != 0u;
    if (text_unl && (item->text_max_chars != 0u || item->caption_max_chars != 0u)) {
        return posting_setup_fail_chan(run, "Refused: TEXT_UNLIMITED requires text and caption limits to be 0.\n");
    }
    if (img_unl && item->image_max != 0u) {
        return posting_setup_fail_chan(run, "Refused: IMAGE_UNLIMITED requires image_max to be 0.\n");
    }
    if (!img_unl && item->image_min > item->image_max) {
        return posting_setup_fail_chan(run, "Refused: image_min must not exceed image_max.\n");
    }
    return true;
}

static bool posting_setup_check_desc_account(const editorial_channel_desc *item, posting_setup_run *run) {
    if (item->mode == EDITORIAL_MODE_API && item->service == CHANNELS_SERVICE_BOT) return true;
    if (posting_route_account_of(&run->facts.content->places, item->channel) != EDITORIAL_ACCOUNT_TEST) return true;
    return posting_setup_fail_chan(run, "Refused: this channel posts with the test bot, which only a Telegram channel has. First call "
                                        "posting_rule_set with kind test_account and enabled=false.\n");
}

static bool posting_setup_check_desc_busy(const editorial_channel_desc *item, posting_setup_run *run) {
    const posting_content_channel *row = &run->facts.content->channels[item->channel - 1u];
    posting_content_busy busy;
    if (row->has_desc == 0u || row->desc.service == item->service) return true;
    busy = posting_content_busy_of(run->facts.content, item->channel);
    if (!busy_words_refuse(run->reader->text, &busy, "service")) return true;
    posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_BUSY, "");
    return false;
}

static bool posting_setup_check_desc_kept(const editorial_channel_desc *item, posting_setup_run *run) {
    return posting_setup_check_desc_account(item, run) && posting_setup_check_desc_busy(item, run);
}

static bool posting_setup_check_desc_rules(const editorial_channel_desc *item, posting_setup_run *run) {
    if (item->mode == EDITORIAL_MODE_API && (item->service < 1u || item->service > EDITORIAL_SERVICES_MAX)) {
        return posting_setup_fail_chan(run, "Refused: API channel descriptor requires service 1 to 8.\n");
    }
    if (item->service == CHANNELS_SERVICE_NOTICE) {
        return posting_setup_fail_chan(run, "Refused: service 6 is for the messages about alerts (kind notices), not for a channel.\n");
    }
    if (item->mode != EDITORIAL_MODE_API && item->service != 0u) {
        return posting_setup_fail_chan(run, "Refused: non-API channel descriptor requires service 0.\n");
    }
    return posting_setup_check_desc_limits(item, run);
}

static bool posting_setup_read_desc_req(args_reader *reader, editorial_channel_desc *item, core_str_t *name) {
    args_field fld_oc = {"outcome_class", "Refused: outcome_class is required (0..4).\n",
                         "Refused: outcome_class must be 0..4.\n", "Refused: outcome_class must be 0..4.\n", 0, EDITORIAL_CLASS_DESK};
    args_field fld_sv = {"service", "Refused: service is required (0..8).\n",
                         "Refused: service must be 0..8.\n", "Refused: service must be 0..8.\n", 0, EDITORIAL_SERVICES_MAX};
    uint64_t ch_val = 0u, md_val = 0u, oc_val = 0u, sv_val = 0u;
    bool enabled = false;
    (void)args_u64(reader, &FIELD_CHANNEL, &ch_val);
    (void)args_u64(reader, &FIELD_MODE, &md_val);
    (void)args_u64(reader, &fld_oc, &oc_val);
    (void)args_u64(reader, &fld_sv, &sv_val);
    (void)args_bool(reader, &FIELD_ENABLED, &enabled);
    (void)args_string(reader, &FIELD_NAME, name);
    item->enabled = enabled ? 1u : 0u;
    return !args_failing(reader) && posting_values_narrow_u8(ch_val, &item->channel) &&
           posting_values_narrow_u8(md_val, &item->mode) && posting_values_narrow_u8(oc_val, &item->outcome_class) &&
           posting_values_narrow_u8(sv_val, &item->service);
}

static bool posting_setup_read_desc_all(args_reader *reader, editorial_channel_desc *item, core_str_t *name) {
    return posting_setup_read_desc_req(reader, item, name) && posting_values_valid_name(*name) &&
           posting_setup_read_desc_u32s(reader, item) && posting_setup_read_desc_u16s(reader, item) &&
           posting_setup_opt_u8(reader, "image_rule", EDITORIAL_IMAGE_PATH, &item->image_rule) &&
           posting_setup_opt_u8(reader, "image_min", EDITORIAL_DESC_IMAGES_MAX, &item->image_min) &&
           posting_setup_opt_u8(reader, "image_max", EDITORIAL_DESC_IMAGES_MAX, &item->image_max) &&
           posting_setup_read_desc_langs(reader, item) && !args_failing(reader);
}

void posting_setup_do_desc(posting_setup_run *run) {
    args_keys keys = {.names = DESC_KEYS_WITH_NAME, .count = 27u};
    editorial_channel_desc item = {0};
    core_str_t name = {0};
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated channel descriptor.\n"};
    (void)args_known(run->reader, &keys);
    if (!posting_setup_read_desc_all(run->reader, &item, &name)) {
        (void)posting_setup_fail_chan(run, "Refused: invalid channel descriptor field or range.\n");
        return;
    }
    if (!posting_setup_check_desc_rules(&item, run) || !posting_setup_check_desc_kept(&item, run)) return;
    (void)posting_values_narrow_u8(name.len, &item.name_bytes);
    tail = posting_setup_emit_channel_desc(run->out, &item, item.name_bytes);
    if (tail == NULL) return;
    memcpy(tail, name.ptr, item.name_bytes);
    ev_commit(run->out);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.desc = &item});
}

static bool posting_setup_read_route(args_reader *reader, editorial_route_set *item) {
    uint64_t r_id = 0u, ch_val = 0u, br_val = 0u, km_val = 0u, lead = 0u, flags = 0u;
    bool enabled = false;
    core_str_t lang = {0};
    (void)args_u64(reader, &FIELD_ROUTE_ID, &r_id);
    (void)args_u64(reader, &FIELD_CHANNEL, &ch_val);
    (void)args_u64(reader, &FIELD_BRAND, &br_val);
    (void)args_u64(reader, &FIELD_KIND_MASK, &km_val);
    (void)args_bool(reader, &FIELD_ENABLED, &enabled);
    (void)args_string(reader, &FIELD_LANG, &lang);
    (void)args_u64(reader, &FIELD_LEAD_S, &lead);
    (void)args_u64(reader, &FIELD_ROUTE_FLAGS, &flags);
    if (args_failing(reader) || !posting_values_valid_lang(lang)) return false;
    item->enabled = enabled ? 1u : 0u;
    memcpy(item->lang, lang.ptr, EDITORIAL_LANG_BYTES);
    return posting_values_narrow_u16(r_id, &item->route_id) && posting_values_narrow_u8(ch_val, &item->channel) &&
           posting_values_narrow_u8(br_val, &item->brand) && posting_values_narrow_u8(km_val, &item->kind_mask) &&
           posting_values_narrow_u32(lead, &item->lead_s) && posting_values_narrow_u8(flags, &item->flags);
}

static drafting_route posting_setup_route_row(const editorial_route_set *item) {
    return (drafting_route){.lead_s = item->lead_s, .route_id = item->route_id, .channel = item->channel, .brand = item->brand,
                            .kind_mask = item->kind_mask, .enabled = item->enabled, .lang = {item->lang[0], item->lang[1]},
                            .flags = item->flags, .used = 1u};
}

void posting_setup_do_route(posting_setup_run *run) {
    args_keys keys = {.names = ROUTE_KEYS, .count = 8u};
    editorial_route_set item = {0};
    drafting_route route;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated route.\n"};
    (void)args_known(run->reader, &keys);
    if (!posting_setup_read_route(run->reader, &item)) {
        (void)posting_setup_fail_chan(run, "Refused: invalid route arguments; lang must be 2 lowercase ASCII letters.\n");
        return;
    }
    if (!posting_setup_emit_route_set(run->out, &item)) return;
    route = posting_setup_route_row(&item);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.route = &route});
}

static bool posting_setup_parse_one_route_item(const json_value_t *obj, uint8_t *kind_out, core_str_t *val_out) {
    const json_value_t *k_val, *v_val;
    uint64_t raw_kind = 0u;
    if (json_type(obj) != JSON_OBJECT || json_len(obj) != 2u) return false;
    k_val = json_obj_get(obj, core_str_from_cstr("kind"));
    v_val = json_obj_get(obj, core_str_from_cstr("value"));
    if (k_val == NULL || v_val == NULL || !json_get_u64(k_val, &raw_kind)) return false;
    if (raw_kind < 1u || raw_kind > EDITORIAL_ROUTE_ID_KIND_MAX) return false;
    if (!json_get_str(v_val, val_out) || !posting_values_valid_route_val(*val_out)) return false;
    return posting_values_narrow_u8(raw_kind, kind_out);
}

static void posting_setup_store_rid_lens(editorial_route_ids_set *item, const uint8_t *lens) {
    item->len_0 = lens[0];
    item->len_1 = lens[1];
    item->len_2 = lens[2];
    item->len_3 = lens[3];
}

static bool posting_setup_collect_route_ids(posting_setup_run *run, editorial_route_ids_set *item, uint32_t *tail_len) {
    const json_value_t *arr = args_value(run->reader, "destinations");
    uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {0};
    size_t count;
    uint32_t offset = 0u;
    if (arr == NULL || json_type(arr) != JSON_ARRAY || json_len(arr) > EDITORIAL_ROUTE_IDS_MAX) return false;
    count = json_len(arr);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t val = {0};
        if (!posting_setup_parse_one_route_item(json_at(arr, idx), &item->kinds[idx], &val)) return false;
        (void)posting_values_narrow_u8(val.len, &lens[idx]);
        memcpy(run->scratch->emit_buf + offset, val.ptr, val.len);
        offset += lens[idx];
    }
    posting_setup_store_rid_lens(item, lens);
    *tail_len = offset;
    return posting_values_narrow_u8(count, &item->id_count);
}

static void posting_setup_emit_rids(posting_setup_run *run, const editorial_route_ids_set *item, uint32_t tail_len) {
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated route ids (hash logged).\n"};
    posting_values_hash_bytes(run->scratch->emit_buf, tail_len, run->value_hash);
    run->has_hash = 1u;
    tail = posting_setup_emit_route_ids_set(run->out, item, tail_len);
    if (tail == NULL) return;
    if (tail_len > 0u) memcpy(tail, run->scratch->emit_buf, tail_len);
    ev_commit(run->out);
    posting_setup_finish(run, &spec);
}

static bool posting_setup_leaves_staff_chat(posting_setup_run *run, const editorial_route_ids_set *item) {
    const uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {item->len_0, item->len_1, item->len_2, item->len_3};
    uint32_t offset = 0u;
    for (uint32_t idx = 0u; idx < item->id_count; idx++) {
        core_str_t value = {.ptr = (const char *)run->scratch->emit_buf + offset, .len = lens[idx]};
        staff_chat_clash clash = staff_chat_check(value, run->facts.owners->staff_chat);
        offset += lens[idx];
        if (item->kinds[idx] != EDITORIAL_ROUTE_ID_CHAT || clash == STAFF_CHAT_FREE) continue;
        return posting_setup_fail_chan(run, clash == STAFF_CHAT_SAME
                                                ? "Refused: this is the staff chat of the messages about alerts (kind notices).\n"
                                                : "Refused: a staff chat is set (kind notices), so a chat must be given as its number (-100...).\n");
    }
    return true;
}

static bool posting_setup_is_id_text(core_str_t value, bool only_digits) {
    static const char digits[] = "0123456789";
    static const char others[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
    for (size_t idx = 0u; idx < value.len; idx++) {
        if (memchr(digits, value.ptr[idx], sizeof digits - 1u) != NULL) continue;
        if (only_digits || memchr(others, value.ptr[idx], sizeof others - 1u) == NULL) return false;
    }
    return true;
}

static const char *posting_setup_id_refusal(uint8_t kind, core_str_t value) {
    if (kind == EDITORIAL_ROUTE_ID_PAGE && !posting_setup_is_id_text(value, true)) {
        return "Refused: the page (kind 2) must be its number, digits only.\n";
    }
    if (kind != EDITORIAL_ROUTE_ID_ACCOUNT && kind != EDITORIAL_ROUTE_ID_LOCATION && kind != EDITORIAL_ROUTE_ID_USER) return NULL;
    if (posting_setup_is_id_text(value, false)) return NULL;
    if (kind == EDITORIAL_ROUTE_ID_ACCOUNT) return "Refused: the account (kind 3) may hold only letters, digits, - and _.\n";
    if (kind == EDITORIAL_ROUTE_ID_LOCATION) return "Refused: the location (kind 4) may hold only letters, digits, - and _.\n";
    return "Refused: the user (kind 7) may hold only letters, digits, - and _.\n";
}

static bool posting_setup_ids_are_usable(posting_setup_run *run, const editorial_route_ids_set *item) {
    const uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {item->len_0, item->len_1, item->len_2, item->len_3};
    uint32_t offset = 0u;
    for (uint32_t idx = 0u; idx < item->id_count; idx++) {
        core_str_t value = {.ptr = (const char *)run->scratch->emit_buf + offset, .len = lens[idx]};
        const char *refusal = posting_setup_id_refusal(item->kinds[idx], value);
        offset += lens[idx];
        if (refusal != NULL) return posting_setup_fail_chan(run, refusal);
    }
    return true;
}

void posting_setup_do_route_ids(posting_setup_run *run) {
    args_keys keys = {.names = ROUTE_IDS_KEYS, .count = 3u};
    uint64_t r_id = 0u, ch_val = 0u;
    uint32_t tail_len = 0u;
    editorial_route_ids_set item = {0};
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_ROUTE_ID_OPT, &r_id);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &ch_val);
    if (args_failing(run->reader) || !posting_setup_collect_route_ids(run, &item, &tail_len)) {
        (void)posting_setup_fail_chan(run, "Refused: destinations must hold 0..4 {kind:1..8, value:1..64 printable ASCII}.\n");
        return;
    }
    if (!posting_setup_leaves_staff_chat(run, &item) || !posting_setup_ids_are_usable(run, &item)) return;
    (void)posting_values_narrow_u16(r_id, &item.route_id);
    (void)posting_values_narrow_u8(ch_val, &item.channel);
    posting_setup_emit_rids(run, &item, tail_len);
}

static void posting_setup_emit_image_base(posting_setup_run *run, core_str_t url) {
    editorial_image_base_set item = {0};
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated image base (hash logged).\n"};
    (void)posting_values_narrow_u16(url.len, &item.base_bytes);
    posting_values_hash_bytes(url.ptr != NULL ? url.ptr : "", url.len, run->value_hash);
    run->has_hash = 1u;
    tail = posting_setup_emit_image_base_set(run->out, &item, item.base_bytes);
    if (tail == NULL) return;
    if (item.base_bytes > 0u) memcpy(tail, url.ptr, item.base_bytes);
    ev_commit(run->out);
    posting_setup_finish(run, &spec);
}

void posting_setup_do_image_base(posting_setup_run *run) {
    args_keys keys = {.names = IMAGE_BASE_KEYS, .count = 1u};
    core_str_t url = {0};
    (void)args_known(run->reader, &keys);
    (void)args_string(run->reader, &FIELD_BASE_URL, &url);
    if (args_failing(run->reader) || (url.len > 0u && !posting_values_valid_https_url(url))) {
        (void)posting_setup_fail_chan(run, "Refused: base_url must be empty or a printable https:// URL (9 to 256 bytes).\n");
        return;
    }
    posting_setup_emit_image_base(run, url);
}

#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/catalog/channels_notices.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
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
static const args_field FIELD_ROUTE_ID_OPT = {"route_id", "Refused: route_id is required (0..64).\n",
    "Refused: route_id must be 0..64.\n", "Refused: route_id must be 0..64.\n", 0, EDITORIAL_ROUTES_MAX};
static const args_field FIELD_BASE_URL = {"base_url", "Refused: base_url is required.\n",
    "Refused: base_url must be a string.\n", "Refused: base_url must be empty or https:// (9..256).\n", 0, 0};

static void posting_setup_refuse_chan(posting_setup_run *run, const char *msg) {
    posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS, msg);
}

static bool posting_setup_fail_chan(posting_setup_run *run, const char *msg) {
    posting_setup_refuse_chan(run, msg);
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

void posting_setup_do_channel(posting_setup_run *run) {
    args_keys keys = {.names = CHANNEL_KEYS, .count = sizeof CHANNEL_KEYS / sizeof CHANNEL_KEYS[0]};
    editorial_channel_set item = {0};
    core_str_t name = {0};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_channel(run->reader, &item, &name)) {
        posting_setup_refuse_chan(run, "Refused: channel name must be 1 to 32 bytes of a-z, 0-9, _ or -.\n");
        return;
    }
    posting_setup_emit_chan_row(run, &item, name);
}

static bool posting_setup_check_desc_account(const editorial_channel_desc *item, posting_setup_run *run) {
    if (item->mode == EDITORIAL_MODE_API && item->service == CHANNELS_SERVICE_BOT) return true;
    if (posting_route_account_of(&run->facts.content->places, item->channel) != EDITORIAL_ACCOUNT_TEST) return true;
    return posting_setup_fail_chan(run, "Refused: this channel posts with the test bot, which only a Telegram channel has. First call "
                                        "posting_rule_set with kind test_account and enabled=false.\n");
}

static bool posting_setup_check_desc_rules(const editorial_channel_desc *item, posting_setup_run *run) {
    const char *limit_err;
    if (item->mode == EDITORIAL_MODE_API && (item->service < 1u || item->service > EDITORIAL_SERVICES_MAX)) {
        return posting_setup_fail_chan(run, "Refused: API channel descriptor requires service 1 to 8.\n");
    }
    if (item->service == CHANNELS_SERVICE_NOTICE) {
        return posting_setup_fail_chan(run, "Refused: service 6 is for the messages about alerts (kind notices), not for a channel.\n");
    }
    if (item->service == CHANNELS_SERVICE_PICTURE) {
        return posting_setup_fail_chan(run, "Refused: service 7 is for the question about replaced pictures, not for a channel.\n");
    }
    if (item->mode != EDITORIAL_MODE_API && item->service != 0u) {
        return posting_setup_fail_chan(run, "Refused: non-API channel descriptor requires service 0.\n");
    }
    limit_err = posting_answer_lines_setup_desc_limit_err(item);
    return limit_err == NULL ? true : posting_setup_fail_chan(run, limit_err);
}

void posting_setup_do_desc(posting_setup_run *run) {
    args_keys keys = {.names = DESC_KEYS_WITH_NAME, .count = sizeof DESC_KEYS_WITH_NAME / sizeof DESC_KEYS_WITH_NAME[0]};
    editorial_channel_desc item = {0};
    core_str_t name = {0};
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated channel descriptor.\n"};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_desc(run->reader, &item, &name) || !core_narrow_u8(name.len, &item.name_bytes)) {
        posting_setup_refuse_chan(run, "Refused: invalid channel descriptor field or range.\n");
        return;
    }
    if (!posting_setup_check_desc_rules(&item, run) || !posting_setup_check_desc_account(&item, run)) return;
    tail = posting_setup_emit_channel_desc(run->out, &item, item.name_bytes);
    if (tail == NULL) return;
    memcpy(tail, name.ptr, item.name_bytes);
    ev_commit(run->out);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.desc = &item});
}

static drafting_route posting_setup_route_row(const editorial_route_set *item) {
    return (drafting_route){.lead_s = item->lead_s, .route_id = item->route_id, .channel = item->channel,
                            .brand = item->brand, .kind_mask = item->kind_mask, .enabled = item->enabled,
                            .lang = {item->lang[0], item->lang[1]}, .flags = item->flags, .used = 1u};
}

void posting_setup_do_route(posting_setup_run *run) {
    args_keys keys = {.names = ROUTE_KEYS, .count = sizeof ROUTE_KEYS / sizeof ROUTE_KEYS[0]};
    editorial_route_set item = {0};
    drafting_route route;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated route.\n"};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_route(run->reader, &item)) {
        posting_setup_refuse_chan(run, "Refused: invalid route arguments; lang must be 2 lowercase ASCII letters.\n");
        return;
    }
    if (!posting_setup_emit_route_set(run->out, &item)) return;
    route = posting_setup_route_row(&item);
    posting_setup_finish_ahead(run, &spec, (drafting_outlook){.route = &route});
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
    posting_setup_finish_first(run, &spec, item);
}

static bool posting_setup_leaves_staff_chat(posting_setup_run *run, const editorial_route_ids_set *item) {
    const posting_setup_state *owners = run->facts.owners;
    const uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {item->len_0, item->len_1, item->len_2, item->len_3};
    uint32_t offset = 0u;
    for (uint32_t idx = 0u; idx < item->id_count; idx++) {
        core_str_t value = {.ptr = (const char *)run->scratch->emit_buf + offset, .len = lens[idx]};
        staff_chat_clash clash = staff_chat_check(value, owners->staff_chat);
        offset += lens[idx];
        if (item->kinds[idx] != EDITORIAL_ROUTE_ID_CHAT || clash == STAFF_CHAT_FREE) continue;
        return posting_setup_fail_chan(run, clash == STAFF_CHAT_SAME
                                                ? "Refused: this is the staff chat of the messages about alerts (kind notices).\n"
                                                : "Refused: a staff chat is set (kind notices), so a chat must be given as its number (-100...).\n");
    }
    return true;
}

static bool posting_setup_ids_are_usable(posting_setup_run *run, const editorial_route_ids_set *item) {
    const uint8_t lens[EDITORIAL_ROUTE_IDS_MAX] = {item->len_0, item->len_1, item->len_2, item->len_3};
    uint32_t offset = 0u;
    for (uint32_t idx = 0u; idx < item->id_count; idx++) {
        core_str_t value = {.ptr = (const char *)run->scratch->emit_buf + offset, .len = lens[idx]};
        const char *refusal = posting_answer_lines_setup_id_refusal(item->kinds[idx], value);
        offset += lens[idx];
        if (refusal != NULL) return posting_setup_fail_chan(run, refusal);
    }
    return true;
}

void posting_setup_do_route_ids(posting_setup_run *run) {
    args_keys keys = {.names = ROUTE_IDS_KEYS, .count = sizeof ROUTE_IDS_KEYS / sizeof ROUTE_IDS_KEYS[0]};
    uint32_t tail_len = 0u;
    editorial_route_ids_set item = {0};
    args_known(run->reader, &keys);
    uint64_t route_id = args_u64_or(run->reader, &FIELD_ROUTE_ID_OPT, 0u);
    uint64_t ch_val = args_u64_or(run->reader, &FIELD_CHANNEL, 0u);
    if (args_failing(run->reader) || !core_narrow_u16(route_id, &item.route_id) || !core_narrow_u8(ch_val, &item.channel) ||
        !posting_answer_lines_setup_collect_route_ids(run->reader, &item, run->scratch->emit_buf, &tail_len)) {
        posting_setup_refuse_chan(run, "Refused: destinations must hold 0..4 {kind:1..8, value:1..64 printable ASCII}.\n");
        return;
    }
    if (!posting_setup_leaves_staff_chat(run, &item) || !posting_setup_ids_are_usable(run, &item)) return;
    posting_setup_emit_rids(run, &item, tail_len);
}

static void posting_setup_emit_image_base(posting_setup_run *run, core_str_t url) {
    editorial_image_base_set item = {0};
    unsigned char *tail;
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated image base (hash logged).\n"};
    item.base_bytes = core_at_most_u16(url.len, EDITORIAL_IMAGE_BASE_MAX);
    posting_values_hash_bytes(url.ptr != NULL ? url.ptr : "", url.len, run->value_hash);
    run->has_hash = 1u;
    tail = posting_setup_emit_image_base_set(run->out, &item, item.base_bytes);
    if (tail == NULL) return;
    if (item.base_bytes > 0u) memcpy(tail, url.ptr, item.base_bytes);
    ev_commit(run->out);
    posting_setup_finish(run, &spec);
}

void posting_setup_do_image_base(posting_setup_run *run) {
    args_keys keys = {.names = IMAGE_BASE_KEYS, .count = sizeof IMAGE_BASE_KEYS / sizeof IMAGE_BASE_KEYS[0]};
    args_known(run->reader, &keys);
    core_str_t url = args_string_or(run->reader, &FIELD_BASE_URL, (core_str_t){0});
    if (args_failing(run->reader) || (url.len > 0u && !posting_values_valid_https_url(url))) {
        posting_setup_refuse_chan(run, "Refused: base_url must be empty or a printable https:// URL (9 to 256 bytes).\n");
        return;
    }
    posting_setup_emit_image_base(run, url);
}

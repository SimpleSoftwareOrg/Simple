#include "apps/club/app/tests/club_trial_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/editorial/drafting/drafting.h"

enum {
    TRIAL_BLOBS_STORE = 201326592,
    TRIAL_BLOBS_ROOM = 16777216,
    TRIAL_DISK_BYTES = 67108864,
    TRIAL_D1_BUF = 16384,
    TRIAL_TEXT_BUF = 2048,
    TRIAL_REPLY_BUF = 16384,
    TRIAL_SYNC_S = 30
};

static const char trial_creds_extra[] =
    "D1_BRAND_1=1a2b3c4d-5e6f-4789-8abc-def012345678 https://hall.example/shows Paper Hall\n"
    "D1_ACCOUNT=acct99\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db99\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-trial-d1-token\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_IMAGE_BASE=https://pics.example/shows/\n";

static const char *const trial_setup_calls[] = {
    "\"action\":\"limits_set\",\"missed_limit_s\":3600,\"planning_window_days\":42",
    "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
    "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1",
    "\"action\":\"editors_set\",\"person\":1,\"role\":2",
    "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true",
    "\"action\":\"image_base_set\",\"base_url\":\"https://pics.example/shows/\"",
    "\"action\":\"channel_set\",\"channel\":10,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_practice\"",
    "\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"tg_practice\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
    "\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_set\",\"route_id\":10,\"channel\":10,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,\"destinations\":[{\"kind\":1,\"value\":\"-1007776665554\"}]",
    "\"action\":\"channel_set\",\"channel\":5,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"ig_main\"",
    "\"action\":\"channel_desc_set\",\"channel\":5,\"mode\":1,\"outcome_class\":1,\"service\":5,\"enabled\":true,"
    "\"flags\":40,\"media_formats\":1,\"image_rule\":1,\"image_max\":4,\"text_max_chars\":2200,"
    "\"caption_max_chars\":1024,\"image_max_bytes\":5242880,\"langs\":[\"en\"],\"name\":\"ig_main\"",
    "\"action\":\"route_set\",\"route_id\":5,\"channel\":5,\"brand\":1,\"kind_mask\":2,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":5,\"destinations\":[{\"kind\":7,\"value\":\"17841400000009999\"}]",
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":5,\"channel\":5,\"parts\":[\"title\"],\"date_style\":\"short\","
    "\"image_max\":2,\"variants\":[\"poster\",\"wide\"]",
    "\"action\":\"channel_set\",\"channel\":2,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"viber_alt\"",
    "\"action\":\"channel_desc_set\",\"channel\":2,\"mode\":1,\"outcome_class\":2,\"service\":2,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"viber_alt\",\"text_max_chars\":768,\"caption_max_chars\":768,"
    "\"image_max_bytes\":1048576,\"media_formats\":1,\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_set\",\"route_id\":2,\"channel\":2,\"brand\":1,\"kind_mask\":4,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":2,\"destinations\":[{\"kind\":5,\"value\":\"viber-alt-01\"}]",
    "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_real\"",
    "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"tg_real\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
    "\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_set\",\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":8,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1007776665551\"}]"};

static _Alignas(16) unsigned char trial_blobs[TRIAL_BLOBS_STORE];
static char trial_d1_buf[TRIAL_D1_BUF];
static char trial_pics_buf[TRIAL_TEXT_BUF];
static char trial_text_buf[TRIAL_TEXT_BUF];
static char trial_reply_buf[TRIAL_REPLY_BUF];
static char trial_args_buf[TRIAL_TEXT_BUF];
static char trial_esc_buf[TRIAL_TEXT_BUF];
static unsigned char trial_after_bytes[CLUB_TRIAL_LOG_SNAP_MAX];
static const club_trial_week_def *trial_active_week;
static bool trial_move_event_flag;
static uint32_t trial_move_event_num;

static size_t trial_append_str(char *dst, size_t cap, size_t used, const char *src) {
    size_t len = strlen(src);
    if (used + len >= cap) {
        return used;
    }
    memcpy(dst + used, src, len);
    dst[used + len] = '\0';
    return used + len;
}

static void trial_fill_pics(const club_trial_event_spec *event) {
    size_t used = 0u;
    trial_pics_buf[0] = '\0';
    if (event->pic_one != NULL) {
        int wrote = snprintf(trial_pics_buf, sizeof trial_pics_buf,
                             "{\\\"variant\\\":\\\"poster\\\",\\\"storage_path\\\":\\\"%s\\\",\\\"sort_order\\\":0}",
                             event->pic_one);
        if (wrote > 0 && (size_t)wrote < sizeof trial_pics_buf) {
            used = (size_t)wrote;
        }
    }
    if (event->pic_two != NULL) {
        (void)snprintf(trial_pics_buf + used, sizeof trial_pics_buf - used,
                       "%s{\\\"variant\\\":\\\"wide\\\",\\\"storage_path\\\":\\\"%s\\\",\\\"sort_order\\\":1}",
                       used > 0u ? "," : "", event->pic_two);
    }
}

static size_t trial_write_event_json(size_t used, const club_trial_event_spec *event) {
    bool moved = trial_move_event_flag && event->number == trial_move_event_num && event->moved_starts_iso != NULL;
    const char *starts = moved ? event->moved_starts_iso : event->starts_iso;
    const char *ends = moved ? event->moved_ends_iso : event->ends_iso;
    int wrote;
    if (used > 0u) {
        used = trial_append_str(trial_d1_buf, sizeof trial_d1_buf, used, ",");
    }
    wrote = snprintf(trial_d1_buf + used, sizeof trial_d1_buf - used,
                     "{\"id\":\"%s\",\"starts\":\"%s\",\"ends\":\"%s\","
                     "\"brand\":\"1a2b3c4d-5e6f-4789-8abc-def012345678\","
                     "\"status\":\"published\",\"name\":\"%s\",\"series\":null,"
                     "\"extra\":null,\"sold_out\":0,\"kind\":\"%s\"}",
                     event->uuid, starts, ends, event->name, event->kind_word);
    return wrote > 0 && (size_t)wrote < sizeof trial_d1_buf - used ? used + (size_t)wrote : used;
}

static size_t trial_write_content_json(size_t used, const club_trial_event_spec *event) {
    int wrote;
    trial_fill_pics(event);
    if (used > 0u) {
        used = trial_append_str(trial_d1_buf, sizeof trial_d1_buf, used, ",");
    }
    wrote = snprintf(trial_d1_buf + used, sizeof trial_d1_buf - used,
                     "{\"id\":\"%s\",\"djs\":\"Group %u\",\"description_en\":\"Trial night\","
                     "\"description_bg\":null,\"short_description_en\":\"\",\"short_description_bg\":\"\","
                     "\"dress_code\":\"\",\"dress_code_bg\":\"\",\"tickets\":\"[]\",\"images\":\"[%s]\"}",
                     event->uuid, (unsigned)event->number, trial_pics_buf);
    return wrote > 0 && (size_t)wrote < sizeof trial_d1_buf - used ? used + (size_t)wrote : used;
}

static uint32_t trial_after_event(core_str_t body) {
    static const char marker[] = "f1000000-0000-0000-0000-0000000000";
    size_t found = core_str_find(body, core_str_from_cstr(marker));
    unsigned number = 0u;
    char digits[3] = {0};
    if (found == CORE_NPOS || body.len - found < sizeof marker + 1u) {
        return 0u;
    }
    memcpy(digits, body.ptr + found + sizeof marker - 1u, 2u);
    return sscanf(digits, "%2x", &number) == 1 ? (uint32_t)number : 0u;
}

static https_outcome trial_reply_json(const https_exchange *call, https_reply *reply, size_t body_used) {
    static const char head[] = "{\"success\":true,\"errors\":[],\"messages\":[],\"result\":[{\"results\":[";
    static const char tail[] = "],\"success\":true,\"meta\":{\"changes\":0}}]}";
    size_t head_len = sizeof head - 1u;
    size_t tail_len = sizeof tail - 1u;
    size_t total = head_len + body_used + tail_len;
    if (total > call->capacity) {
        return HTTPS_TOO_LARGE;
    }
    memcpy(call->answer, head, head_len);
    if (body_used > 0u) {
        memcpy(call->answer + head_len, trial_d1_buf, body_used);
    }
    memcpy(call->answer + head_len + body_used, tail, tail_len);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = total;
    return HTTPS_ANSWERED;
}

static https_outcome trial_serve_d1(const https_exchange *call, https_reply *reply) {
    bool is_list = core_str_find(call->wire->body, core_str_from_cstr("AS sold_out")) != CORE_NPOS;
    bool is_content = core_str_find(call->wire->body, core_str_from_cstr("LIMIT 5),")) != CORE_NPOS;
    uint32_t after = trial_after_event(call->wire->body);
    size_t used = 0u;
    trial_d1_buf[0] = '\0';
    for (uint32_t idx = after; (is_list || is_content) && idx < CLUB_TRIAL_EVENTS; idx++) {
        const club_trial_event_spec *event = &trial_active_week->events[idx];
        used = is_content ? trial_write_content_json(used, event) : trial_write_event_json(used, event);
    }
    return trial_reply_json(call, reply, used);
}

static https_outcome trial_serve(void *context, const https_exchange *call, https_reply *reply) {
    (void)context;
    if (call == NULL || call->wire == NULL || reply == NULL) {
        return HTTPS_UNREACHABLE;
    }
    if (!core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return HTTPS_UNREACHABLE;
    }
    return trial_serve_d1(call, reply);
}

static bool trial_add(size_t *used, core_str_t part) {
    if (part.len > sizeof trial_text_buf - *used) return false;
    memcpy(trial_text_buf + *used, part.ptr, part.len);
    *used += part.len;
    return true;
}

static bool trial_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    const core_str_t parts[] = {core_str_from_cstr("ACCESS_ISSUER="), hostsim_setting("issuer"),
                                core_str_from_cstr("\nACCESS_AUDIENCE="), hostsim_setting("audience"),
                                core_str_from_cstr("\nACCESS_READER_CLIENT_ID="), hostsim_setting("reader_client_id"),
                                core_str_from_cstr("\nACCESS_MODE=enforce\nCLUB_OWNERS=caller01@example.org\n"),
                                core_str_from_cstr(trial_creds_extra)};
    size_t used = 0u;
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        if (!trial_add(&used, parts[index])) return false;
    }
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){trial_text_buf, used}, 0600) == PORTS_KFS_OK;
}

static bool trial_save_reply(uint32_t client) {
    core_str_t answer = hostsim_body_of(&club_sim_host, client);
    size_t copy_len = answer.len < sizeof trial_reply_buf - 1u ? answer.len : sizeof trial_reply_buf - 1u;
    if (copy_len > 0u) {
        memcpy(trial_reply_buf, answer.ptr, copy_len);
    }
    trial_reply_buf[copy_len] = '\0';
    return trial_reply_buf[0] != '\0' && strstr(trial_reply_buf, "\"isError\":true") == NULL;
}

static bool trial_call_tool(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    int wrote = snprintf(trial_text_buf, sizeof trial_text_buf,
                         "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                         "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                         tool, arguments);
    trial_reply_buf[0] = '\0';
    if (wrote <= 0 || (size_t)wrote >= sizeof trial_text_buf) {
        return false;
    }
    request.body = (core_str_t){trial_text_buf, (size_t)wrote};
    club_sim_host.client_count = 0u;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) {
        return false;
    }
    return trial_save_reply(client);
}

bool club_trial_call_posting(const char *arguments) {
    return trial_call_tool("posting", arguments);
}

static bool trial_hex_after(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(trial_reply_buf, marker);
    if (found == NULL || strlen(found) < strlen(marker) + digits) {
        return false;
    }
    memcpy(dest, found + strlen(marker), digits);
    dest[digits] = '\0';
    return strspn(dest, "0123456789abcdef") == digits;
}

bool club_trial_post_hex(const club_trial_event_spec *event, char out_hex[33]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    memset(event_id, 0, sizeof event_id);
    event_id[0] = 0xf1u;
    event_id[15] = event->number;
    if (!drafting_post_id(event_id, event->channel, "en", post_id)) {
        return false;
    }
    for (uint32_t pos = 0u; pos < EDITORIAL_ID_BYTES; pos++) {
        (void)snprintf(out_hex + pos * 2u, 3u, "%02x", (unsigned)post_id[pos]);
    }
    return true;
}

static bool trial_approve_post(const char *post_hex) {
    char hash[65];
    (void)snprintf(trial_args_buf, sizeof trial_args_buf, "\"action\":\"show\",\"post_id\":\"%s\"", post_hex);
    if (!trial_call_tool("posting", trial_args_buf) || !trial_hex_after("content_hash: ", hash, 64u)) {
        return false;
    }
    (void)snprintf(trial_args_buf, sizeof trial_args_buf,
                   "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post_hex, hash);
    return trial_call_tool("posting", trial_args_buf);
}

static bool trial_schedule_post(const char *post_hex, int64_t due_utc) {
    (void)snprintf(trial_args_buf, sizeof trial_args_buf,
                   "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld", post_hex, (long long)due_utc);
    return trial_call_tool("posting", trial_args_buf);
}

bool club_trial_schedule_refused_without_approval(const club_trial_event_spec *event, int64_t due_utc) {
    char post_hex[33];
    return club_trial_post_hex(event, post_hex) && !trial_schedule_post(post_hex, due_utc);
}

static bool trial_edit_post(const char *post_hex, const char *text) {
    if (!club_trial_escape_text(text, trial_esc_buf, sizeof trial_esc_buf)) {
        return false;
    }
    (void)snprintf(trial_args_buf, sizeof trial_args_buf,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post_hex, trial_esc_buf);
    return trial_call_tool("posting", trial_args_buf);
}

static bool trial_withdraw_post(const char *post_hex) {
    (void)snprintf(trial_args_buf, sizeof trial_args_buf, "\"action\":\"withdraw\",\"post_id\":\"%s\"", post_hex);
    return trial_call_tool("posting", trial_args_buf);
}

static uint32_t trial_bit(uint32_t fault) {
    return 1u << fault;
}

static bool trial_row_has(const club_trial_plan *plan, uint32_t idx, uint32_t fault) {
    if (plan->row_fault[idx] == fault) {
        return true;
    }
    return idx == 0u && plan->row_fault[idx] == 0u && (plan->log_mask & trial_bit(fault)) != 0u;
}

static bool trial_finish_event(const club_trial_plan *plan, uint32_t idx, const char *post_hex) {
    if (trial_row_has(plan, idx, CLUB_TRIAL_FAULT_NOT_PLANNED)) {
        return true;
    }
    if (!trial_schedule_post(post_hex, plan->week->rows[idx].due_utc)) {
        return false;
    }
    if (trial_row_has(plan, idx, CLUB_TRIAL_FAULT_WITHDRAWN)) {
        return trial_withdraw_post(post_hex);
    }
    return true;
}

static bool trial_plan_one_event(const club_trial_plan *plan, uint32_t idx) {
    char post_hex[33];
    if (!club_trial_post_hex(&plan->week->events[idx], post_hex)) {
        return false;
    }
    if (!trial_edit_post(post_hex, plan->week->rows[idx].text)) {
        return false;
    }
    if (trial_row_has(plan, idx, CLUB_TRIAL_FAULT_UNAPPROVED)) {
        return true;
    }
    if (!trial_approve_post(post_hex)) {
        return false;
    }
    return trial_finish_event(plan, idx, post_hex);
}

static bool trial_compose_and_plan_weekly(const club_trial_plan *plan, uint32_t channel, const char *key) {
    char post_hex[33];
    int64_t event_start = plan->week->weekly_due_utc + 86400;
    (void)snprintf(trial_args_buf, sizeof trial_args_buf,
                   "\"action\":\"compose\",\"key\":\"%s\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"%s\"",
                   key, (unsigned)channel, (long long)event_start, plan->week->weekly_text);
    if (!trial_call_tool("posting", trial_args_buf) || !trial_hex_after("post: ", post_hex, 32u)) {
        return false;
    }
    return trial_approve_post(post_hex) && trial_schedule_post(post_hex, plan->week->weekly_due_utc);
}

static const hostsim_serve_ops trial_serve_ops = {.serve = trial_serve};

static bool trial_start_host(const club_trial_week_def *week) {
    const root_config *root = club_sim_root(0);
    hostsim_config given = {.root = root, .wall_start = week->start_wall_s, .serve = &trial_serve_ops,
                            .blobs = {trial_blobs, sizeof trial_blobs, hostsim_push_mark(root) + TRIAL_BLOBS_ROOM}};
    trial_active_week = week;
    trial_move_event_flag = false;
    trial_move_event_num = 0u;
    if (!club_disk_ready_for(&given, TRIAL_DISK_BYTES) || !hostsim_init(&club_sim_host, &given)) {
        return false;
    }
    return trial_write_creds() && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool trial_run_setup_calls(void) {
    size_t count = sizeof trial_setup_calls / sizeof trial_setup_calls[0];
    for (size_t idx = 0u; idx < count; idx++) {
        if (!trial_call_tool("posting", trial_setup_calls[idx])) {
            return false;
        }
    }
    return true;
}

static bool trial_sync_once(void) {
    return trial_call_tool("sync", "\"action\":\"run\"") && hostsim_run_for(&club_sim_host, TRIAL_SYNC_S * 1000u) == HOSTSIM_RUNNING;
}

static uint32_t trial_find_moved_num(const club_trial_plan *plan) {
    for (uint32_t idx = 0u; idx < CLUB_TRIAL_EVENTS; idx++) {
        if (plan->row_fault[idx] == CLUB_TRIAL_FAULT_MOVED) {
            return idx + 1u;
        }
    }
    return (plan->log_mask & trial_bit(CLUB_TRIAL_FAULT_MOVED)) != 0u ? 1u : 0u;
}

static bool trial_build_extras(const club_trial_plan *plan) {
    uint32_t move_num = trial_find_moved_num(plan);
    if (plan->extra_real_channel && !trial_compose_and_plan_weekly(plan, CLUB_TRIAL_TG_REAL, "trial-real-dup")) {
        return false;
    }
    if (move_num != 0u) {
        trial_move_event_flag = true;
        trial_move_event_num = move_num;
        return trial_sync_once();
    }
    return true;
}

bool club_trial_build(const club_trial_plan *plan) {
    uint32_t weekly_channel = plan->weekly_channel != 0u ? plan->weekly_channel : CLUB_TRIAL_TG_PRACTICE;
    if ((plan->log_mask & trial_bit(CLUB_TRIAL_FAULT_WEEKLY_OTHER)) != 0u) {
        weekly_channel = CLUB_TRIAL_VIBER;
    }
    if (!trial_start_host(plan->week) || !trial_run_setup_calls() || !trial_sync_once()) {
        return false;
    }
    for (uint32_t idx = 0u; idx < CLUB_TRIAL_EVENTS; idx++) {
        if (!trial_plan_one_event(plan, idx)) {
            return false;
        }
    }
    if (!trial_compose_and_plan_weekly(plan, weekly_channel, plan->week->weekly_key)) {
        return false;
    }
    return trial_build_extras(plan);
}

bool club_trial_snap_take(club_trial_snap *snap) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA);
    snap->byte_len = 0u;
    snap->fsyncs = club_disk_fsyncs();
    snap->free_bytes = 0u;
    if (files.ops->free_bytes(files.ctx, &snap->free_bytes) != PORTS_KFS_OK) {
        return false;
    }
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){snap->bytes, sizeof snap->bytes}, &snap->byte_len) == PORTS_KFS_OK;
}

bool club_trial_snap_same(const club_trial_snap *before) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA);
    size_t after_len = 0u;
    uint64_t free_after = 0u;
    if (club_disk_fsyncs() != before->fsyncs) {
        return false;
    }
    if (files.ops->free_bytes(files.ctx, &free_after) != PORTS_KFS_OK || free_after != before->free_bytes) {
        return false;
    }
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"),
            (ports_room_t){trial_after_bytes, sizeof trial_after_bytes}, &after_len) != PORTS_KFS_OK) {
        return false;
    }
    return after_len == before->byte_len && memcmp(trial_after_bytes, before->bytes, before->byte_len) == 0;
}

postshadow_app_reply club_trial_compare(const char *week_arg, const char *channel_map, const char *exp_buf, size_t exp_len) {
    postshadow_app_query query = {
        .export_data = (const unsigned char *)exp_buf,
        .export_size = exp_len,
        .week = week_arg,
        .channel_map = channel_map,
        .tolerance_s = 900u,
        .has_tolerance = true,
        .show_text = false};
    return postshadow_app_run(hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA), &query);
}

bool club_trial_has_text(const char *haystack, const char *needle) {
    return haystack != NULL && needle != NULL && strstr(haystack, needle) != NULL;
}

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/people/catalog/people_catalog.h"

const char TWO_WEEKS_TEST_CHAT[] = "-1001110002221";
const char TWO_WEEKS_REAL_CHAT[] = "-1002220003331";
const char TWO_WEEKS_STAFF_CHAT[] = "-1009990008881";
const char TWO_WEEKS_TEST_KEY[] = "TELEGRAM_BOT_TOKEN_TEST";
const char TWO_WEEKS_LIVE_KEY[] = "TELEGRAM_BOT_TOKEN";
const char TWO_WEEKS_STAFF_KEY[] = "TELEGRAM_STAFF_BOT_TOKEN";
const char TWO_WEEKS_IMAGE_BASE[] = "https://media.example.test/weekly";
const char TWO_WEEKS_PIC_ONE[] = "https://media.example.test/weekly/week-one.jpg";
const char TWO_WEEKS_PIC_TWO[] = "https://media.example.test/weekly/week-two.jpg";
const char TWO_WEEKS_WEEK_ONE_TEXT[] = "Week one programme: Friday and Saturday nights.";
const char TWO_WEEKS_WEEK_ONE_EDIT[] = "Week one programme: doors open at 20:00.";
const char TWO_WEEKS_WEEK_TWO_TEXT[] = "Week two programme: Friday and Saturday nights.";
const char TWO_WEEKS_WEEK_TWO_EDIT[] = "Week two programme: doors open at 20:30.";

static const char TWO_WEEKS_OWNER_EMAIL[] = "owner@venue-example.test";
static const char TWO_WEEKS_APPROVER_EMAIL[] = "approver@venue-example.test";
static const char TWO_WEEKS_NOTICES_ARGS[] =
    "{\"kind\":\"notices\",\"chat\":\"-1009990008881\",\"enabled\":true,\"daily\":\"10:00\",\"quiet_from\":\"23:00\",\"quiet_to\":\"09:00\"}";

typedef struct two_weeks_setup_step {
    uint16_t slot;
    uint16_t tool;
    const char *args;
} two_weeks_setup_step;

typedef struct two_weeks_call_spec {
    uint32_t person;
    uint16_t slot;
    uint16_t tool;
    const char *args;
} two_weeks_call_spec;

static const two_weeks_setup_step TWO_WEEKS_SETUP_STEPS[] = {
    {EDITORIAL_SCOPE, 16u, "{\"person\":1,\"role\":2}"},
    {EDITORIAL_SCOPE, 16u, "{\"person\":2,\"role\":2}"},
    {EDITORIAL_SCOPE, 17u, "{\"person\":2,\"enabled\":true}"},
    {EDITORIAL_SCOPE, TWO_WEEKS_TOOL_RULE,
     "{\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
     "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1}"},
    {EDITORIAL_SCOPE, 10u, "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"weekly_bot\"}"},
    {EDITORIAL_SCOPE, 11u,
     "{\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,\"langs\":[\"en\"],"
     "\"name\":\"weekly_bot\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,\"image_rule\":1,\"image_max\":1}"},
    {EDITORIAL_SCOPE, 12u, "{\"route_id\":1,\"channel\":1,\"brand\":0,\"kind_mask\":0,\"enabled\":true,\"lang\":\"en\"}"},
    {EDITORIAL_SCOPE, TWO_WEEKS_TOOL_RULE, "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}"},
    {EDITORIAL_SCOPE, 13u, "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1001110002221\"}]}"},
    {EDITORIAL_SCOPE, 14u, "{\"base_url\":\"https://media.example.test/weekly\"}"},
    {EDITORIAL_SCOPE, TWO_WEEKS_TOOL_RULE,
     "{\"kind\":\"cadence\",\"channel\":1,\"max_per_day\":1,\"pref_hour\":18,\"pref_minute\":0,\"quiet_weekdays\":0,\"order_rank\":0,\"lead_s\":0}"},
    {EDITORIAL_SCOPE, 15u, "{\"missed_limit_s\":21600,\"planning_window_days\":30}"},
    {CHANNELS_SCOPE, TWO_WEEKS_TOOL_SWITCH, "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"}
};

static two_weeks_world two_weeks_ctx;
static _Alignas(8) unsigned char two_weeks_wire[CALL_REQUEST_BYTES + 2048];
static char two_weeks_args_buf[1024];

two_weeks_world *two_weeks_state(void) {
    return &two_weeks_ctx;
}

unsigned char *two_weeks_wire_buf(uint32_t *cap_out) {
    if (cap_out != NULL) *cap_out = posting_kit_u32(sizeof two_weeks_wire);
    return two_weeks_wire;
}

int64_t two_weeks_local_utc(int32_t day_index, int32_t hour, int32_t minute) {
    return (int64_t)TWO_WEEKS_MON_ONE_UTC + (int64_t)day_index * TWO_WEEKS_DAY_S + (int64_t)hour * TWO_WEEKS_HOUR_S + (int64_t)minute * TWO_WEEKS_MIN_S;
}

void two_weeks_copy_text(char *dst, uint32_t cap, core_str_t src) {
    uint32_t len = src.len < cap - 1u ? posting_kit_u32(src.len) : cap - 1u;
    if (len > 0u) memcpy(dst, src.ptr, len);
    dst[len] = '\0';
}

static void two_weeks_seed_person(ctest_t *test, uint32_t person, const char *email) {
    size_t elen = strlen(email);
    people_added added = {.person = person, .email_bytes = posting_kit_u16(elen)};
    memcpy(two_weeks_wire, &added, sizeof added);
    memcpy(two_weeks_wire + sizeof added, email, elen);
    posting_kit_i64(test, posting_bench_routed(two_weeks_ctx.bench, POSTING_FOREIGN_PEOPLE_ADDED, two_weeks_wire,
                         posting_kit_u32(sizeof added + elen)), EVSTEP_DONE, __LINE__);
}

static void two_weeks_name_owners(ctest_t *test, bool is_approver_too) {
    size_t used = sizeof(people_owners_seeded) + sizeof TWO_WEEKS_OWNER_EMAIL - 1u;
    people_owners_seeded seed = {.count = 1u, .email_1_bytes = sizeof TWO_WEEKS_OWNER_EMAIL - 1u};
    memcpy(two_weeks_wire + sizeof seed, TWO_WEEKS_OWNER_EMAIL, sizeof TWO_WEEKS_OWNER_EMAIL - 1u);
    if (is_approver_too) {
        seed.count = 2u;
        seed.email_2_bytes = sizeof TWO_WEEKS_APPROVER_EMAIL - 1u;
        memcpy(two_weeks_wire + used, TWO_WEEKS_APPROVER_EMAIL, sizeof TWO_WEEKS_APPROVER_EMAIL - 1u);
        used += sizeof TWO_WEEKS_APPROVER_EMAIL - 1u;
    }
    memcpy(two_weeks_wire, &seed, sizeof seed);
    posting_kit_i64(test, posting_bench_routed(two_weeks_ctx.bench, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, two_weeks_wire, posting_kit_u32(used)),
                 EVSTEP_DONE, __LINE__);
}

static void two_weeks_seed_owner(ctest_t *test) {
    two_weeks_seed_person(test, TWO_WEEKS_OWNER, TWO_WEEKS_OWNER_EMAIL);
    two_weeks_seed_person(test, TWO_WEEKS_APPROVER, TWO_WEEKS_APPROVER_EMAIL);
    two_weeks_name_owners(test, false);
}

void two_weeks_make_the_approver_an_owner(ctest_t *test) {
    two_weeks_name_owners(test, true);
}

static bool two_weeks_read_reply(uint16_t reply_kind, char *out, uint32_t cap) {
    const posting_bench_record *rec = posting_bench_first_kind(two_weeks_ctx.bench, reply_kind);
    call_reply reply;
    core_buf_t buf;
    out[0] = '\0';
    if (rec == NULL || rec->head.len < CALL_REPLY_BYTES) return false;
    memcpy(&reply, rec->payload, sizeof reply);
    if (!core_buf_init(&buf, out, cap - 1u)) return false;
    if (rows_render(rec->payload + CALL_REPLY_BYTES, rec->head.len - CALL_REPLY_BYTES, &buf) != ROWS_RENDERED) return false;
    out[buf.len] = '\0';
    return reply.is_error == 0u;
}

static bool two_weeks_send_call(ctest_t *test, const two_weeks_call_spec *spec) {
    size_t alen = strlen(spec->args);
    uint16_t reply_kind = spec->slot == CHANNELS_SCOPE ? CHANNELS_CALL_REPLY : EDITORIAL_CALL_REPLY;
    call_request req = {.ticket = {.conn = 7000u, .person = spec->person, .tool = spec->tool, .caller = 1u},
                        .starts = two_weeks_ctx.starts, .address = {.system = 1u, .slot = spec->slot}, .args_bytes = posting_kit_u32(alen)};
    posting_kit_true(test, alen <= sizeof two_weeks_wire - sizeof req, __LINE__);
    memcpy(two_weeks_wire, &req, sizeof req);
    memcpy(two_weeks_wire + sizeof req, spec->args, alen);
    posting_kit_i64(test, posting_bench_routed(two_weeks_ctx.bench, POSTING_FOREIGN_CALL_REQUEST_7, two_weeks_wire,
                         posting_kit_u32(sizeof req + alen)), EVSTEP_DONE, __LINE__);
    if (posting_bench_first_kind(two_weeks_ctx.bench, reply_kind) == NULL) reply_kind = EDITORIAL_CALL_REPLY;
    return two_weeks_read_reply(reply_kind, two_weeks_ctx.reply, sizeof two_weeks_ctx.reply);
}

bool two_weeks_call(ctest_t *test, uint16_t slot, uint16_t tool, const char *args) {
    const two_weeks_call_spec spec = {.person = TWO_WEEKS_OWNER, .slot = slot, .tool = tool, .args = args};
    return two_weeks_send_call(test, &spec);
}

bool two_weeks_call_as(ctest_t *test, uint32_t person, uint16_t tool, const char *args) {
    const two_weeks_call_spec spec = {.person = person, .slot = EDITORIAL_SCOPE, .tool = tool, .args = args};
    return two_weeks_send_call(test, &spec);
}

bool two_weeks_switch_as(ctest_t *test, uint32_t person, const char *args) {
    const two_weeks_call_spec spec = {.person = person, .slot = CHANNELS_SCOPE, .tool = TWO_WEEKS_TOOL_SWITCH, .args = args};
    return two_weeks_send_call(test, &spec);
}

void two_weeks_set_key(ctest_t *test, uint8_t key_num, uint8_t action) {
    two_weeks_ctx.key_change_seq += 1u;
    channels_key_changed evt = {.at_utc = two_weeks_ctx.now_utc, .change = two_weeks_ctx.key_change_seq,
                                .person = TWO_WEEKS_OWNER, .key = key_num, .action = action};
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK) {
        evt.is_set = 1u;
        evt.fingerprint[0] = posting_kit_u8(0x30u + key_num);
    }
    posting_kit_i64(test, posting_bench_step(two_weeks_ctx.bench, CHANNELS_KEY_CHANGED, &evt, sizeof evt), EVSTEP_DONE, __LINE__);
    if (key_num == TWO_WEEKS_KEY_TEST) two_weeks_ctx.has_test_key = evt.is_set;
    if (key_num == TWO_WEEKS_KEY_LIVE) two_weeks_ctx.has_live_key = evt.is_set;
    if (key_num == TWO_WEEKS_KEY_STAFF) two_weeks_ctx.has_staff_key = evt.is_set;
}

bool two_weeks_switch(ctest_t *test, bool enabled) {
    const char *args = enabled ? "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}" : "{\"channel\":1,\"enabled\":false}";
    const char *code;
    int len;
    if (two_weeks_call(test, CHANNELS_SCOPE, TWO_WEEKS_TOOL_SWITCH, args)) return true;
    code = strstr(two_weeks_ctx.reply, "leaves=\"");
    if (!enabled || code == NULL) return false;
    len = snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf,
                   "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"leaves\":\"%.16s\"}", code + 8);
    posting_kit_true(test, len > 0 && (size_t)len < sizeof two_weeks_args_buf, __LINE__);
    return two_weeks_call(test, CHANNELS_SCOPE, TWO_WEEKS_TOOL_SWITCH, two_weeks_args_buf);
}

bool two_weeks_set_dest(ctest_t *test, const char *chat) {
    int len = snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf, "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"%s\"}]}", chat);
    posting_kit_true(test, len > 0 && (size_t)len < sizeof two_weeks_args_buf, __LINE__);
    return two_weeks_call(test, EDITORIAL_SCOPE, 13u, two_weeks_args_buf);
}

bool two_weeks_set_test_bot(ctest_t *test, bool enabled) {
    const char *args = enabled ? "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}"
                               : "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":false}";
    return two_weeks_call(test, EDITORIAL_SCOPE, TWO_WEEKS_TOOL_RULE, args);
}

static void two_weeks_run_setup_table(ctest_t *test) {
    size_t count = sizeof TWO_WEEKS_SETUP_STEPS / sizeof TWO_WEEKS_SETUP_STEPS[0];
    for (size_t idx = 0u; idx < count; idx++) {
        posting_kit_true(test, two_weeks_call(test, TWO_WEEKS_SETUP_STEPS[idx].slot, TWO_WEEKS_SETUP_STEPS[idx].tool,
                        TWO_WEEKS_SETUP_STEPS[idx].args), __LINE__);
    }
}

void two_weeks_open_sunday(ctest_t *test, bool with_notices) {
    ev_started started = {.starts = 1u};
    memset(&two_weeks_ctx, 0, sizeof two_weeks_ctx);
    two_weeks_ctx.bench = approval_kit_bench();
    two_weeks_ctx.starts = 1u;
    two_weeks_ctx.next_msg_id = 101u;
    two_weeks_ctx.now_utc = TWO_WEEKS_SUN_SETUP_UTC + 10 * TWO_WEEKS_HOUR_S;
    posting_kit_true(test, e2e_open(two_weeks_ctx.bench), __LINE__);
    simclock_wall_set(&two_weeks_ctx.bench->clock, two_weeks_ctx.now_utc, 0u);
    posting_kit_i64(test, posting_bench_step(two_weeks_ctx.bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE, __LINE__);
    two_weeks_seed_owner(test);
    two_weeks_set_key(test, TWO_WEEKS_KEY_TEST, CHANNELS_KEY_SET);
    two_weeks_set_key(test, TWO_WEEKS_KEY_STAFF, CHANNELS_KEY_SET);
    two_weeks_run_setup_table(test);
    if (!with_notices) return;
    posting_kit_true(test, two_weeks_call(test, EDITORIAL_SCOPE, TWO_WEEKS_TOOL_RULE, TWO_WEEKS_NOTICES_ARGS), __LINE__);
    two_weeks_drain_now(test);
}

bool two_weeks_extract_field(const char *haystack, const char *label, char *out, uint32_t width) {
    const char *found = strstr(haystack, label);
    size_t llen = strlen(label);
    if (found == NULL || strlen(found + llen) < width) return false;
    memcpy(out, found + llen, width);
    out[width] = '\0';
    return true;
}

static bool two_weeks_post_kv(ctest_t *test, uint16_t tool, const char *post_hex, const char *tail) {
    int len = snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf, "{\"post_id\":\"%s\"%s}", post_hex, tail);
    posting_kit_true(test, len > 0 && (size_t)len < sizeof two_weeks_args_buf, __LINE__);
    return two_weeks_call_as(test, TWO_WEEKS_APPROVER, tool, two_weeks_args_buf);
}

bool two_weeks_compose(ctest_t *test, const two_weeks_draft_spec *spec) {
    int len = snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf,
                       "{\"key\":\"%s\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\",\"image_url\":\"%s\"}",
                       spec->key, (long long)spec->start_utc, spec->text, spec->pic);
    posting_kit_true(test, len > 0 && (size_t)len < sizeof two_weeks_args_buf, __LINE__);
    if (!two_weeks_call_as(test, TWO_WEEKS_APPROVER, TWO_WEEKS_TOOL_COMPOSE, two_weeks_args_buf)) return false;
    return two_weeks_extract_field(two_weeks_ctx.reply, "post: ", two_weeks_ctx.last_post, 32u);
}

bool two_weeks_show(ctest_t *test, const char *post_hex) {
    if (!two_weeks_post_kv(test, POSTING_TOOL_SHOW, post_hex, "")) return false;
    two_weeks_copy_text(two_weeks_ctx.show_reply, sizeof two_weeks_ctx.show_reply, core_str_from_cstr(two_weeks_ctx.reply));
    return true;
}

static void two_weeks_record_approved(const char *post_hex, const char *chat, const char *key_name) {
    const char *mark = strstr(two_weeks_ctx.show_reply, "\ntext:\n");
    const char *end = mark != NULL ? strchr(mark + 7u, '\n') : NULL;
    two_weeks_approved_rec *slot;
    size_t len;
    if (two_weeks_ctx.approved_count >= TWO_WEEKS_APPROVED_MAX) return;
    slot = &two_weeks_ctx.approved[two_weeks_ctx.approved_count];
    two_weeks_ctx.approved_count++;
    memset(slot, 0, sizeof *slot);
    two_weeks_copy_text(slot->post_hex, sizeof slot->post_hex, core_str_from_cstr(post_hex));
    two_weeks_copy_text(slot->chat, sizeof slot->chat, core_str_from_cstr(chat));
    two_weeks_copy_text(slot->key_name, sizeof slot->key_name, core_str_from_cstr(key_name));
    if (mark == NULL) return;
    len = end != NULL ? (size_t)(end - (mark + 7u)) : strlen(mark + 7u);
    two_weeks_copy_text(slot->text, sizeof slot->text, (core_str_t){mark + 7u, len});
}

bool two_weeks_approve(ctest_t *test, const char *post_hex, const char *chat, const char *key_name) {
    char hash[TWO_WEEKS_HASH_MAX + 1u];
    char tail[96];
    if (!two_weeks_show(test, post_hex) || !two_weeks_extract_field(two_weeks_ctx.show_reply, "content_hash: ", hash, TWO_WEEKS_HASH_MAX)) return false;
    (void)snprintf(tail, sizeof tail, ",\"content_hash\":\"%s\"", hash);
    if (!two_weeks_post_kv(test, POSTING_TOOL_APPROVE, post_hex, tail)) return false;
    two_weeks_record_approved(post_hex, chat, key_name);
    return true;
}

bool two_weeks_schedule_utc(ctest_t *test, const char *post_hex, int64_t due_utc) {
    char tail[64];
    (void)snprintf(tail, sizeof tail, ",\"due_utc\":%lld", (long long)due_utc);
    return two_weeks_post_kv(test, POSTING_TOOL_SCHEDULE, post_hex, tail);
}

bool two_weeks_schedule_at(ctest_t *test, const char *post_hex, const char *when_text) {
    char tail[64];
    (void)snprintf(tail, sizeof tail, ",\"at\":\"%s\"", when_text);
    return two_weeks_post_kv(test, POSTING_TOOL_SCHEDULE, post_hex, tail);
}

bool two_weeks_edit(ctest_t *test, const char *post_hex, const char *text) {
    char tail[320];
    (void)snprintf(tail, sizeof tail, ",\"text\":\"%s\"", text);
    return two_weeks_post_kv(test, POSTING_TOOL_EDIT, post_hex, tail);
}

bool two_weeks_withdraw(ctest_t *test, const char *post_hex) {
    return two_weeks_post_kv(test, POSTING_TOOL_WITHDRAW, post_hex, ",\"reason_code\":1");
}

bool two_weeks_resolve(ctest_t *test, const char *pub_hex, const char *outcome, const char *msg_id) {
    int len = msg_id != NULL
        ? snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf, "{\"pub_id\":\"%s\",\"outcome\":\"%s\",\"message\":\"%s\"}", pub_hex, outcome, msg_id)
        : snprintf(two_weeks_args_buf, sizeof two_weeks_args_buf, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", pub_hex, outcome);
    posting_kit_true(test, len > 0 && (size_t)len < sizeof two_weeks_args_buf, __LINE__);
    return two_weeks_call_as(test, TWO_WEEKS_APPROVER, POSTING_TOOL_RESOLVE, two_weeks_args_buf);
}

static void two_weeks_step_both(ctest_t *test, uint32_t advance_s) {
    clock_tick tick = {0};
    simclock_advance(&two_weeks_ctx.bench->clock, (uint64_t)advance_s * 1000u);
    two_weeks_ctx.bench->tick_at_s += advance_s;
    two_weeks_ctx.now_utc += (int64_t)advance_s;
    tick.at_s = two_weeks_ctx.bench->tick_at_s;
    tick.missed = advance_s > 0u ? advance_s - 1u : 0u;
    posting_kit_i64(test, posting_bench_step(two_weeks_ctx.bench, EDITORIAL_CLOCK_TICK, &tick, sizeof tick), EVSTEP_DONE, __LINE__);
    posting_kit_i64(test, posting_bench_step(two_weeks_ctx.bench, CHANNELS_CLOCK_TICK, &tick, sizeof tick), EVSTEP_DONE, __LINE__);
    two_weeks_ctx.tick_count += 1u;
    two_weeks_check_invariants(test);
}

void two_weeks_drain_now(ctest_t *test) {
    for (uint32_t round = 0u; round < 6u; round++) two_weeks_step_both(test, 1u);
}

void two_weeks_advance_to(ctest_t *test, int64_t target_utc) {
    while (two_weeks_ctx.now_utc < target_utc) {
        int64_t left = target_utc - two_weeks_ctx.now_utc;
        uint32_t step = left > TWO_WEEKS_STEP_S ? TWO_WEEKS_STEP_S : posting_kit_seconds(left);
        two_weeks_ctx.urgent_seen = 0u;
        two_weeks_step_both(test, step);
        if (two_weeks_ctx.urgent_seen != 0u && left > 6u) two_weeks_drain_now(test);
    }
}

void two_weeks_stall_to(ctest_t *test, int64_t target_utc) {
    int64_t delta = target_utc - two_weeks_ctx.now_utc;
    posting_kit_true(test, delta > 0, __LINE__);
    simclock_advance(&two_weeks_ctx.bench->clock, (uint64_t)delta * 1000u);
    two_weeks_ctx.now_utc = target_utc;
    two_weeks_restart(test);
}

void two_weeks_restart(ctest_t *test) {
    const evstep_area *area = &two_weeks_ctx.bench->area;
    uint32_t offset = 0u;
    rawfile_record raw;
    ev_started item;
    posting_kit_true(test, posting_bench_restart(two_weeks_ctx.bench), __LINE__);
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &raw)) {
        if (raw.head.kind == EV_KIND_STARTED && raw.head.len == sizeof item) {
            memcpy(&item, raw.payload, sizeof item);
            two_weeks_ctx.starts = item.starts;
        }
        offset += raw.size;
    }
    two_weeks_drain_now(test);
}

void two_weeks_morning(ctest_t *test, const char *show_post) {
    posting_kit_true(test, two_weeks_call_as(test, TWO_WEEKS_APPROVER, POSTING_TOOL_WAITING, "{}"), __LINE__);
    two_weeks_copy_text(two_weeks_ctx.waiting_reply, sizeof two_weeks_ctx.waiting_reply, core_str_from_cstr(two_weeks_ctx.reply));
    posting_kit_true(test, two_weeks_call_as(test, TWO_WEEKS_APPROVER, POSTING_TOOL_WAITING_ALL, "{}"), __LINE__);
    posting_kit_true(test, two_weeks_call_as(test, TWO_WEEKS_APPROVER, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    two_weeks_copy_text(two_weeks_ctx.alerts_reply, sizeof two_weeks_ctx.alerts_reply, core_str_from_cstr(two_weeks_ctx.reply));
    if (show_post != NULL && show_post[0] != '\0') posting_kit_true(test, two_weeks_show(test, show_post), __LINE__);
}

#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    PROM_SYS_BOT = 1,
    PROM_SYS_NON_BOT = 2,
    PROM_SYS_DUE_S = 3600,
    PROM_SYS_SOON_S = 600,
    PROM_SYS_PAUSE_S = 3600,
    PROM_SYS_LONG_LIMIT_S = 21600,
    PROM_SYS_SHORT_LIMIT_S = 600,
    PROM_SYS_OTHER_EVENT = 42
};

static char prom_sys_show_text[8192];
static char prom_sys_where_text[8192];
static char prom_sys_wait_text[8192];
static char prom_sys_sched_text[4096];
static char prom_sys_args[512];
static uint8_t prom_sys_post_id[EDITORIAL_ID_BYTES];
static char prom_sys_post_hex[33];

static void prom_sys_set_key(ctest_t *test, uint8_t key, uint8_t action, uint32_t change) {
    channels_key_changed event = {0};
    event.at_utc = POSTING_BENCH_START_UTC + (int64_t)change;
    event.change = change;
    event.key = key;
    event.action = action;
    event.person = APPROVAL_KIT_PERSON;
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK) {
        event.is_set = 1u;
        event.fingerprint[0] = 0x42u;
    }
    if (action == CHANNELS_KEY_BACK) event.has_previous = 1u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

typedef struct prom_sys_chan_spec {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t service;
} prom_sys_chan_spec;

typedef struct prom_sys_dest {
    char *text;
    size_t cap;
} prom_sys_dest;

typedef struct prom_sys_step {
    uint8_t key_action;
    uint8_t reserved[3];
    uint32_t change;
    goes_out_why want;
} prom_sys_step;

static void prom_sys_channel_set(ctest_t *test, const prom_sys_chan_spec *spec) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + 4u];
    const editorial_channel_set item = {.channel = spec->channel, .mode = spec->mode, .enabled = spec->enabled,
                                        .lang_count = 1u, .name_bytes = 4u};
    const editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 1024u, .image_max_bytes = 5242880u, .sched_max_s = 86400u,
        .flags = 3u, .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 4u, .channel = spec->channel,
        .mode = spec->mode, .outcome_class = 2u, .service = spec->service, .enabled = 1u,
        .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE);
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room,
                                          (uint32_t)(sizeof item + 4u)), EVSTEP_DONE);
}

static void prom_sys_channel(ctest_t *test, const prom_sys_chan_spec *spec) {
    prom_sys_channel_set(test, spec);
    if (spec->enabled == 0u || spec->mode != EDITORIAL_MODE_API) return;
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), spec->channel, 1u), EVSTEP_DONE);
}

static void prom_sys_set_limit(ctest_t *test, uint32_t limit_s) {
    const editorial_missed_limit_set limit = {.limit_s = limit_s};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
}

static void prom_sys_clear_place(ctest_t *test, uint8_t channel) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + 64u];
    const size_t base_len = strlen(APPROVAL_KIT_BASE);
    const editorial_route_ids_set ids = {.channel = channel, .id_count = 1u,
                                         .kinds = {EDITORIAL_ROUTE_ID_OTHER}, .len_0 = (uint8_t)base_len};
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, APPROVAL_KIT_BASE, base_len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, room, (uint32_t)(sizeof ids + base_len)), EVSTEP_DONE);
}

static void prom_sys_quiet(ctest_t *test, uint16_t kind) {
    editorial_rule_quiet_date quiet = {0};
    CHECK(test, rules_day_from_ymd(2027, 1, 15, &quiet.local_day));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, &quiet, sizeof quiet), EVSTEP_DONE);
}

static void prom_sys_other_call(ctest_t *test, uint8_t channel, uint16_t status, const char *body) {
    const int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s + 10;
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START + 86400, .end_utc = APPROVAL_KIT_START + 90000,
                                .brand = 1u, .status = 1u};
    const e2e_post_spec spec = {.num = PROM_SYS_OTHER_EVENT, .channel = channel, .mode = 1u,
                                .text = "Other show", .event_after_s = 93600u, .due_utc = due_utc};
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    posting_bench_id(event.event_id, 0x20u, PROM_SYS_OTHER_EVENT);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 20u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void prom_sys_halt(ctest_t *test, uint8_t channel) {
    prom_sys_other_call(test, channel, 401u, "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}");
}

static void prom_sys_pause(ctest_t *test, uint8_t channel, uint32_t retry_s) {
    char body[128];
    (void)snprintf(body, sizeof body, "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":%u}}", retry_s);
    prom_sys_other_call(test, channel, 429u, body);
}

static void prom_sys_note_post_id(uint32_t event_num, uint8_t channel) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    uint8_t want_event[EDITORIAL_ID_BYTES];
    posting_bench_id(want_event, 0x20u, event_num);
    for (uint32_t slot = 0u; slot < posts->count; slot++) {
        if (posts->entries[slot].channel != channel ||
            memcmp(posts->entries[slot].event_id, want_event, EDITORIAL_ID_BYTES) != 0) continue;
        memcpy(prom_sys_post_id, posts->entries[slot].post_id, EDITORIAL_ID_BYTES);
        for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
            (void)snprintf(prom_sys_post_hex + idx * 2u, 3u, "%02x", prom_sys_post_id[idx]);
        }
        return;
    }
}

static void prom_sys_capture_text(ctest_t *test, uint16_t tool, const char *args, prom_sys_dest dest) {
    const char *got;
    size_t len;
    CHECK(test, approval_kit_tool(test, tool, args));
    got = approval_kit_reply();
    len = strlen(got);
    if (len >= dest.cap) len = dest.cap - 1u;
    memcpy(dest.text, got, len);
    dest.text[len] = '\0';
}

static void prom_sys_check_says(ctest_t *test, const char *text, const char *lead, const char *frag) {
    const char *line = strstr(text, lead);
    CHECK_EQ_U64(test, line != NULL, frag[0] != '\0');
    if (line == NULL) return;
    CHECK(test, strstr(line, frag) != NULL);
    CHECK(test, strstr(line + 1, lead) == NULL);
}

static void prom_sys_check_waiting(ctest_t *test, const char *text, const char *frag) {
    static char row[1024];
    const char *found = strstr(text, prom_sys_post_hex);
    if (found == NULL) return;
    (void)snprintf(row, sizeof row, "%.*s", (int)strcspn(found, "\n"), found);
    if (frag[0] == '\0') CHECK(test, strstr(row, " as_things_stand=") == NULL);
    else CHECK(test, strstr(row, frag) != NULL || strstr(row, " state=waits, ") != NULL || strstr(row, " state=waiting, the channel is stopped") != NULL);
}

static void prom_sys_check_all_places(ctest_t *test, const char *frag) {
    (void)snprintf(prom_sys_args, sizeof prom_sys_args, "{\"post_id\":\"%s\"}", prom_sys_post_hex);
    prom_sys_capture_text(test, POSTING_TOOL_SHOW, prom_sys_args, (prom_sys_dest){prom_sys_show_text, sizeof prom_sys_show_text});
    prom_sys_capture_text(test, POSTING_TOOL_WHERE, "{\"event_id\":\"20000000000000000000000000000029\"}",
                          (prom_sys_dest){prom_sys_where_text, sizeof prom_sys_where_text});
    prom_sys_capture_text(test, POSTING_TOOL_WAITING, "{}", (prom_sys_dest){prom_sys_wait_text, sizeof prom_sys_wait_text});
    prom_sys_check_says(test, prom_sys_show_text, "as things stand: ", frag);
    prom_sys_check_says(test, prom_sys_where_text, " as_things_stand=", frag);
    prom_sys_check_waiting(test, prom_sys_wait_text, frag);
}

static const char *prom_sys_frag_of(goes_out_why why) {
    static const char *const FRAGS[GOES_OUT_WHYS] = {
        [GOES_OUT_BY_ITSELF] = "", [GOES_OUT_NO_YES] = "", [GOES_OUT_OLD_ONLINE] = "old message of this post",
        [GOES_OUT_DISABLED] = "switched off in its settings", [GOES_OUT_OFF] = "publishing is switched off",
        [GOES_OUT_STOPPED] = "this channel is stopped", [GOES_OUT_NO_PLACE] = "no place is set",
        [GOES_OUT_QUIET_DAY] = "quiet day", [GOES_OUT_PAUSED] = "too late for this post",
        [GOES_OUT_TOO_LONG] = "longer than this channel takes", [GOES_OUT_NO_KEY] = "key of this channel is missing",
        [GOES_OUT_BY_HAND] = "not posted through its API", [GOES_OUT_AT_THE_DESK] = "not posted through its API",
        [GOES_OUT_LATER] = "later than planned", [GOES_OUT_NOT_ALLOWED] = "do not allow a word or a price",
        [GOES_OUT_HANDED_OVER] = "worked by hand before it left"};
    return FRAGS[why];
}

static goes_out_say prom_sys_current_promise(bool is_quiet, goes_out_why *why_out) {
    const posting_bench *bench = approval_kit_bench();
    const posting_alerts_state *alerts = posting_bench_alerts(bench);
    const goes_out_facts goes = {
        .content = posting_bench_content(bench),
        .held = {.alerts = alerts, .channels = posting_bench_pubs(bench)->channels,
                 .now_utc = POSTING_BENCH_START_UTC + (int64_t)bench->tick_at_s},
        .keys_gone = goes_out_keys_gone(alerts), .rules = posting_bench_rules(bench), .refuses = rules_refuse_text};
    const posts_entry *entry = posts_find(posting_bench_posts(bench), prom_sys_post_id);
    const goes_out_plan plan = {.post_id = prom_sys_post_id, .due_utc = entry->due_utc,
                                .channel = entry->channel, .is_quiet = is_quiet ? 1u : 0u};
    *why_out = goes_out_as_things_stand(&goes, &plan);
    return goes_out_promise(&goes, &plan);
}

static void prom_sys_seed_plan(ctest_t *test, uint8_t key_mode, int64_t due_s) {
    const uint8_t service = key_mode == 3u ? PROM_SYS_NON_BOT : PROM_SYS_BOT;
    const prom_sys_chan_spec spec = {PROM_SYS_BOT, EDITORIAL_MODE_API, 1u, service};
    approval_kit_open(test, PROM_SYS_BOT, 3u);
    prom_sys_channel(test, &spec);
    if (key_mode == 0u) prom_sys_set_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_REMOVED, 1u);
    if (key_mode == 2u) prom_sys_set_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_SET, 1u);
    prom_sys_set_limit(test, PROM_SYS_LONG_LIMIT_S);
    approval_kit_draft(test, PROM_SYS_BOT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance\""));
    CHECK(test, approval_kit_approve(test));
    prom_sys_note_post_id(APPROVAL_KIT_EVENT, PROM_SYS_BOT);
    (void)snprintf(prom_sys_args, sizeof prom_sys_args, "{\"post_id\":\"%s\",\"due_utc\":%lld}",
                   prom_sys_post_hex, (long long)(POSTING_BENCH_START_UTC + due_s));
}

static void prom_sys_apply_too_long(ctest_t *test) {
    editorial_channel_desc desc = posting_bench_content(approval_kit_bench())->channels[PROM_SYS_BOT - 1u].desc;
    unsigned char room[sizeof desc + 4u];
    desc.text_max_chars = 3u;
    desc.caption_max_chars = 3u;
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE);
}

static uint8_t prom_sys_service_now(void) {
    return posting_bench_content(approval_kit_bench())->channels[PROM_SYS_BOT - 1u].desc.service;
}

static void prom_sys_apply_more(ctest_t *test, goes_out_why why) {
    const prom_sys_chan_spec manual = {PROM_SYS_BOT, EDITORIAL_MODE_MANUAL, 1u, prom_sys_service_now()};
    const prom_sys_chan_spec desk = {PROM_SYS_BOT, EDITORIAL_MODE_DESK, 1u, prom_sys_service_now()};
    if (why == GOES_OUT_PAUSED) prom_sys_set_limit(test, PROM_SYS_SHORT_LIMIT_S);
    if (why == GOES_OUT_PAUSED) prom_sys_pause(test, PROM_SYS_BOT, PROM_SYS_PAUSE_S);
    else if (why == GOES_OUT_TOO_LONG) prom_sys_apply_too_long(test);
    else if (why == GOES_OUT_NO_KEY) prom_sys_set_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_REMOVED, 2u);
    else if (why == GOES_OUT_BY_HAND) prom_sys_channel(test, &manual);
    else if (why == GOES_OUT_AT_THE_DESK) prom_sys_channel(test, &desk);
    else if (why == GOES_OUT_LATER) prom_sys_pause(test, PROM_SYS_BOT, 7200u);
}

static void prom_sys_apply_why(ctest_t *test, goes_out_why why) {
    const prom_sys_chan_spec disabled = {PROM_SYS_BOT, EDITORIAL_MODE_API, 0u, prom_sys_service_now()};
    if (why == GOES_OUT_DISABLED) prom_sys_channel(test, &disabled);
    else if (why == GOES_OUT_OFF) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), PROM_SYS_BOT, 0u), EVSTEP_DONE);
    else if (why == GOES_OUT_STOPPED) prom_sys_halt(test, PROM_SYS_BOT);
    else if (why == GOES_OUT_NO_PLACE) prom_sys_clear_place(test, PROM_SYS_BOT);
    else if (why == GOES_OUT_QUIET_DAY) prom_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
    else prom_sys_apply_more(test, why);
}

static void prom_sys_check_first_sentence(ctest_t *test, goes_out_say say, goes_out_why why) {
    const char *text = prom_sys_sched_text;
    const char *frag = prom_sys_frag_of(why);
    const bool by_hand = why == GOES_OUT_BY_HAND;
    const bool says_goes = strstr(text, " goes out on ") != NULL;
    CHECK_EQ_U64(test, says_goes, say == GOES_OUT_SAY_GOES && why == GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, strstr(text, ", but as things stand it will not go out: ") != NULL, say == GOES_OUT_SAY_NOT && !by_hand);
    CHECK_EQ_U64(test, strstr(text, stands_now_key_unknown_words()) != NULL, say == GOES_OUT_SAY_PLANNED);
    CHECK_EQ_U64(test, strstr(text, " is ready for a person to post by hand on ") != NULL, by_hand);
    if (by_hand || frag[0] == '\0') return;
    text = strstr(text, frag);
    CHECK(test, text != NULL);
    if (text != NULL) CHECK(test, strstr(text + 1, frag) == NULL);
}

static void prom_sys_check_one_case(ctest_t *test, uint8_t key_mode, goes_out_why why) {
    const int64_t due_s = why == GOES_OUT_PAUSED || why == GOES_OUT_LATER ? PROM_SYS_SOON_S : PROM_SYS_DUE_S;
    const prom_sys_dest sched_dest = {prom_sys_sched_text, sizeof prom_sys_sched_text};
    const bool is_after = why == GOES_OUT_QUIET_DAY || why == GOES_OUT_NO_PLACE;
    goes_out_why got_why = GOES_OUT_BY_ITSELF;
    goes_out_say got_say;
    prom_sys_seed_plan(test, key_mode, due_s);
    if (!is_after) prom_sys_apply_why(test, why);
    prom_sys_capture_text(test, POSTING_TOOL_SCHEDULE, prom_sys_args, sched_dest);
    got_say = prom_sys_current_promise(false, &got_why);
    prom_sys_check_first_sentence(test, got_say, got_why);
    if (is_after) prom_sys_apply_why(test, why);
    got_say = prom_sys_current_promise(why == GOES_OUT_QUIET_DAY, &got_why);
    if (key_mode >= 2u) CHECK_EQ_U64(test, got_why, why == GOES_OUT_NO_PLACE ? GOES_OUT_NO_YES : why);
    prom_sys_check_all_places(test, prom_sys_frag_of(got_why));
}

static bool prom_sys_is_of_the_bot(goes_out_why why) {
    return why == GOES_OUT_NO_KEY || why == GOES_OUT_STOPPED || why == GOES_OUT_PAUSED || why == GOES_OUT_LATER;
}

static void prom_sys_check_keys_pair(ctest_t *test, uint8_t first_key, uint8_t second_key) {
    static const goes_out_why REASONS[] = {
        GOES_OUT_BY_ITSELF, GOES_OUT_DISABLED, GOES_OUT_OFF, GOES_OUT_STOPPED, GOES_OUT_NO_PLACE,
        GOES_OUT_QUIET_DAY, GOES_OUT_PAUSED, GOES_OUT_TOO_LONG, GOES_OUT_NO_KEY,
        GOES_OUT_BY_HAND, GOES_OUT_AT_THE_DESK, GOES_OUT_LATER};
    for (uint32_t key_mode = first_key; key_mode <= second_key; key_mode++) {
        for (uint32_t idx = 0u; idx < sizeof REASONS / sizeof REASONS[0]; idx++) {
            if (key_mode == 3u && prom_sys_is_of_the_bot(REASONS[idx])) continue;
            prom_sys_check_one_case(test, (uint8_t)key_mode, REASONS[idx]);
        }
    }
}

static void t_keys_missing_and_unknown_all_reasons(ctest_t *test) {
    prom_sys_check_keys_pair(test, 0u, 1u);
}

static void t_keys_there_and_not_needed_all_reasons(ctest_t *test) {
    prom_sys_check_keys_pair(test, 2u, 3u);
}

static void prom_sys_step_and_check(ctest_t *test, const prom_sys_step *step) {
    goes_out_why why = GOES_OUT_BY_ITSELF;
    if (step->key_action != 0u) {
        prom_sys_set_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, step->key_action, step->change);
    }
    (void)prom_sys_current_promise(step->want == GOES_OUT_QUIET_DAY, &why);
    CHECK_EQ_U64(test, why, step->want);
    prom_sys_check_all_places(test, prom_sys_frag_of(step->want));
}

static void t_lifecycle_stop_off_quiet_and_key(ctest_t *test) {
    static const prom_sys_step stop_step = {0u, {0}, 0u, GOES_OUT_STOPPED};
    static const prom_sys_step go_step = {0u, {0}, 0u, GOES_OUT_BY_ITSELF};
    static const prom_sys_step off_step = {0u, {0}, 0u, GOES_OUT_OFF};
    static const prom_sys_step quiet_step = {0u, {0}, 0u, GOES_OUT_QUIET_DAY};
    static const prom_sys_step gone_step = {CHANNELS_KEY_REMOVED, {0}, 2u, GOES_OUT_NO_KEY};
    static const prom_sys_step back_step = {CHANNELS_KEY_BACK, {0}, 3u, GOES_OUT_BY_ITSELF};
    uint32_t before;
    prom_sys_seed_plan(test, 2u, PROM_SYS_DUE_S);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SCHEDULE, prom_sys_args));
    prom_sys_halt(test, PROM_SYS_BOT);
    prom_sys_step_and_check(test, &stop_step);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), PROM_SYS_BOT, 1u), EVSTEP_DONE);
    prom_sys_step_and_check(test, &go_step);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), PROM_SYS_BOT, 0u), EVSTEP_DONE);
    prom_sys_step_and_check(test, &off_step);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), PROM_SYS_BOT, 1u), EVSTEP_DONE);
    prom_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
    prom_sys_step_and_check(test, &quiet_step);
    prom_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_REMOVED);
    prom_sys_step_and_check(test, &gone_step);
    prom_sys_step_and_check(test, &back_step);
    before = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, PROM_SYS_DUE_S + 60u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    CHECK(test, approval_kit_calls() > before);
}

static void t_stale_after_rule_change_never_says_goes_out(ctest_t *test) {
    static const char word[] = "dance";
    unsigned char payload[sizeof(editorial_rule_term) + sizeof word - 1u];
    editorial_rule_term rule = {.term_bytes = sizeof word - 1u};
    prom_sys_seed_plan(test, 2u, PROM_SYS_DUE_S);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SCHEDULE, prom_sys_args));
    memcpy(payload, &rule, sizeof rule);
    memcpy(payload + sizeof rule, word, sizeof word - 1u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED,
                                          payload, sizeof payload), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 2u), EVSTEP_DONE);
    (void)snprintf(prom_sys_args, sizeof prom_sys_args, "{\"post_id\":\"%s\"}", prom_sys_post_hex);
    prom_sys_capture_text(test, POSTING_TOOL_SHOW, prom_sys_args,
                          (prom_sys_dest){prom_sys_show_text, sizeof prom_sys_show_text});
    CHECK(test, strstr(prom_sys_show_text, "state: stale") != NULL);
    CHECK(test, strstr(prom_sys_show_text, "goes out on") == NULL);
    CHECK(test, strstr(prom_sys_show_text, "as things stand:") == NULL);
}

CTEST_SUITE("posting_promise_system",
            {"keys_missing_and_unknown_all_reasons", t_keys_missing_and_unknown_all_reasons},
            {"keys_there_and_not_needed_all_reasons", t_keys_there_and_not_needed_all_reasons},
            {"lifecycle_stop_off_quiet_and_key", t_lifecycle_stop_off_quiet_and_key},
            {"stale_after_rule_change_never_says_goes_out", t_stale_after_rule_change_never_says_goes_out})

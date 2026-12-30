#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum {
    KG_ROWS = 5000,
    KG_REPLAY_ROWS = 1050,
    KG_SPLIT_ROW = 525,
    KG_CHANNEL = 1,
    KG_DUE = POSTING_BENCH_START_UTC + 50,
    KG_BASE_TIME = 1800000000
};

static const char KG_OK_BODY[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static posting_bench kg_bench;
static chan_keys_state kg_chan_state;
static posting_alerts_state kg_alert_state;
static posting_alerts_state kg_saved_state;

static uint32_t kg_next_rand(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed;
}

static channels_key_changed kg_make_event(uint8_t key, uint8_t action, uint32_t change, int64_t at_utc) {
    channels_key_changed event;
    memset(&event, 0, sizeof event);
    event.at_utc = at_utc;
    event.change = change;
    event.key = key;
    event.action = action;
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK || action == CHANNELS_KEY_REMOVED) event.person = 1u;
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK || action == CHANNELS_KEY_RENEWED) {
        event.is_set = 1u;
        event.fingerprint[0] = 0x42u;
    }
    if (action == CHANNELS_KEY_BACK) event.has_previous = 1u;
    return event;
}

static channels_key_changed kg_gen_event(uint32_t *seed, uint32_t index) {
    uint8_t key = (uint8_t)(1u + kg_next_rand(seed) % 5u);
    uint8_t action = (uint8_t)(1u + kg_next_rand(seed) % CHANNELS_KEY_ACTION_MAX);
    uint32_t change = action == CHANNELS_KEY_MISSING_AT_START ? 0u : 1u + (kg_next_rand(seed) % 12u);
    int64_t at_utc = KG_BASE_TIME + (int64_t)(kg_next_rand(seed) % 300u);
    channels_key_changed event = kg_make_event(key, action, change, at_utc);
    if (action == CHANNELS_KEY_FOUND_AT_START) {
        event.is_set = (uint8_t)(kg_next_rand(seed) % 2u);
        event.fingerprint[0] = event.is_set != 0u ? 0x19u : 0u;
    }
    if (index % 37u == 0u) event.person = 0u;
    if (index % 53u == 0u) event.reserved[0] = 1u;
    return event;
}

static const ev_fold *kg_chan_key_fold(void) {
    const ev_selector *selector = &chan_keys_module.selectors[0];
    for (size_t index = 0u; index < selector->fold_count; index++) {
        if (selector->folds[index].entry == &channels_key_changed_entry) return &selector->folds[index];
    }
    return NULL;
}

static void t_five_thousand_rows_agree_with_chan_keys(ctest_t *test) {
    const ev_fold *chan_fold = kg_chan_key_fold();
    uint32_t seed = 20261226u;
    CHECK(test, chan_fold != NULL);
    if (chan_fold == NULL) return;
    memset(&kg_chan_state, 0, sizeof kg_chan_state);
    posting_alerts_init(&kg_alert_state);
    for (uint32_t row = 0u; row < KG_ROWS; row++) {
        channels_key_changed event = kg_gen_event(&seed, row);
        ev_head head = {.kind = CHANNELS_KEY_CHANGED, .len = sizeof event, .time_us = (int64_t)(row + 1u) * 1000000};
        unsigned char raw[sizeof event];
        memcpy(raw, &event, sizeof event);
        chan_fold->fold(&kg_chan_state, &head, raw);
        CHECK(test, posting_alerts_fold(&kg_alert_state, &head, &event));
        for (uint32_t key = 1u; key <= POSTING_KEYS_ROWS; key++) {
            const chan_keys_row *chan_row = chan_keys_row_of(&kg_chan_state, key);
            bool chan_there = chan_row != NULL && chan_row->is_set != 0u;
            bool alert_there = posting_alerts_key_of(&kg_alert_state, key) == POSTING_ALERTS_KEY_THERE;
            CHECK_EQ_U64(test, alert_there ? 1u : 0u, chan_there ? 1u : 0u);
        }
    }
    CHECK_EQ_U64(test, posting_alerts_unapplied(&kg_alert_state), chan_keys_unapplied_count(&kg_chan_state));
}

static const chan_keys_state *kg_bench_chan_keys(const posting_bench *bench) {
    uint32_t bytes = 0u;
    uint16_t selector = evplan_selector_named(&bench->plan, 0, "channels.keys");
    return evplan_state(&bench->plan, 0, selector, &bytes);
}

static void kg_setup_telegram_post(ctest_t *test, uint32_t num) {
    e2e_chan_spec chan = {.channel = KG_CHANNEL, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 0u};
    e2e_post_spec spec = {.num = num, .channel = KG_CHANNEL, .mode = 1u, .text = "Key state check", .due_utc = KG_DUE};
    CHECK(test, e2e_open(&kg_bench));
    CHECK_EQ_I64(test, e2e_set_channel(&kg_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&kg_bench, KG_CHANNEL, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&kg_bench, KG_CHANNEL, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&kg_bench, &spec), EVSTEP_DONE);
}

static goes_out_say kg_promise_for(uint32_t num, goes_out_why *why_out) {
    const posting_content_state *content = posting_bench_content(&kg_bench);
    const posting_alerts_state *alerts = posting_bench_alerts(&kg_bench);
    const publications_book *pubs = posting_bench_pubs(&kg_bench);
    uint8_t post_id[EDITORIAL_ID_BYTES];
    goes_out_facts facts = {.content = content,
                            .held = {.alerts = alerts, .channels = pubs->channels, .now_utc = POSTING_BENCH_START_UTC},
                            .keys_gone = goes_out_keys_gone(alerts)};
    goes_out_plan plan = {.post_id = post_id, .due_utc = KG_DUE, .channel = KG_CHANNEL};
    posting_bench_id(post_id, 0x10u, num);
    if (why_out != NULL) *why_out = goes_out_as_things_stand(&facts, &plan);
    return goes_out_promise(&facts, &plan);
}

static void kg_push_key(ctest_t *test, uint8_t key, uint8_t action, uint32_t change) {
    channels_key_changed event = kg_make_event(key, action, change, POSTING_BENCH_START_UTC + (int64_t)change);
    CHECK_EQ_I64(test, posting_bench_step(&kg_bench, CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static uint8_t kg_pub_state_of(ctest_t *test, uint32_t num) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    e2e_pub_id_of(num, 1u, KG_CHANNEL, pub_id);
    rec = publications_by_id(posting_bench_pubs(&kg_bench), pub_id);
    CHECK(test, rec != NULL);
    return rec == NULL ? 0u : rec->state;
}

static void t_real_modules_removed_key_says_not_and_sends_nothing(ctest_t *test) {
    e2e_answer_spec missing = {.status = 0u, .outcome = OUTCALL_OUTCOME_NOT_CONFIGURED, .exchanged = 0u, .body = ""};
    goes_out_why why = GOES_OUT_BY_ITSELF;
    kg_setup_telegram_post(test, 10u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_SET, 1u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_REMOVED, 2u);
    CHECK_EQ_U64(test, kg_promise_for(10u, &why), GOES_OUT_SAY_NOT);
    CHECK_EQ_U64(test, why, GOES_OUT_NO_KEY);
    CHECK_EQ_I64(test, e2e_tick_channels(&kg_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&kg_bench, &missing), EVSTEP_DONE);
    e2e_drain_editorial(&kg_bench, 3u);
    CHECK(test, kg_pub_state_of(test, 10u) != 3u);
}

static void t_real_modules_brought_back_says_goes_and_sends(ctest_t *test) {
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = KG_OK_BODY};
    goes_out_why why = GOES_OUT_DISABLED;
    kg_setup_telegram_post(test, 11u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_SET, 1u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_REMOVED, 2u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_BACK, 3u);
    CHECK_EQ_U64(test, kg_promise_for(11u, &why), GOES_OUT_SAY_GOES);
    CHECK_EQ_U64(test, why, GOES_OUT_BY_ITSELF);
    CHECK_EQ_I64(test, e2e_tick_channels(&kg_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&kg_bench, &answer), EVSTEP_DONE);
    e2e_drain_editorial(&kg_bench, 3u);
    CHECK_EQ_U64(test, kg_pub_state_of(test, 11u), 3u);
}

static void t_real_modules_never_set_says_planned_and_sends_nothing(ctest_t *test) {
    e2e_answer_spec missing = {.status = 0u, .outcome = OUTCALL_OUTCOME_NOT_CONFIGURED, .exchanged = 0u, .body = ""};
    goes_out_why why = GOES_OUT_DISABLED;
    kg_setup_telegram_post(test, 12u);
    CHECK_EQ_U64(test, kg_promise_for(12u, &why), GOES_OUT_SAY_PLANNED);
    CHECK_EQ_U64(test, why, GOES_OUT_BY_ITSELF);
    CHECK_EQ_I64(test, e2e_tick_channels(&kg_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&kg_bench, &missing), EVSTEP_DONE);
    e2e_drain_editorial(&kg_bench, 3u);
    CHECK(test, kg_pub_state_of(test, 12u) != 3u);
}

static void t_real_modules_no_event_working_key_says_planned_and_sends(ctest_t *test) {
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = KG_OK_BODY};
    goes_out_why why = GOES_OUT_DISABLED;
    kg_setup_telegram_post(test, 13u);
    CHECK_EQ_U64(test, kg_promise_for(13u, &why), GOES_OUT_SAY_PLANNED);
    CHECK_EQ_U64(test, why, GOES_OUT_BY_ITSELF);
    CHECK_EQ_I64(test, e2e_tick_channels(&kg_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&kg_bench, &answer), EVSTEP_DONE);
    e2e_drain_editorial(&kg_bench, 3u);
    CHECK_EQ_U64(test, kg_pub_state_of(test, 13u), 3u);
}

static void t_real_modules_staff_key_changes_nothing(ctest_t *test) {
    goes_out_why why = GOES_OUT_DISABLED;
    kg_setup_telegram_post(test, 14u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_LIVE, CHANNELS_KEY_SET, 1u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_STAFF, CHANNELS_KEY_SET, 2u);
    kg_push_key(test, POSTING_KEYS_TELEGRAM_BOT_STAFF, CHANNELS_KEY_REMOVED, 3u);
    CHECK_EQ_U64(test, kg_promise_for(14u, &why), GOES_OUT_SAY_GOES);
    CHECK_EQ_U64(test, why, GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, goes_out_keys_gone(posting_bench_alerts(&kg_bench)), 0u);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(&kg_bench)), 0u);
}

static void kg_refold_bench(ctest_t *test, posting_bench *bench) {
    uint32_t offset = 0u;
    rawfile_record record;
    evplan_clear_states(&bench->plan, 0u);
    while (offset < bench->area.used) {
        ev_head head;
        CHECK(test, rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &record));
        head = evstep_head_of(&record);
        evstep_fold(&bench->plan, 0u, &head, record.payload);
        offset += record.size;
    }
    CHECK_EQ_U64(test, offset, bench->area.used);
}

static void t_real_modules_replay_1050_key_rows_with_restart(ctest_t *test) {
    uint32_t seed = 999123u;
    const posting_alerts_state *alerts;
    const chan_keys_state *chan_keys;
    CHECK(test, e2e_open(&kg_bench));
    for (uint32_t row = 0u; row < KG_REPLAY_ROWS; row++) {
        channels_key_changed event = kg_gen_event(&seed, row);
        evstep_rc expected = event.reserved[0] != 0u ? EVSTEP_INVALID : EVSTEP_DONE;
        CHECK_EQ_I64(test, posting_bench_step(&kg_bench, CHANNELS_KEY_CHANGED, &event, sizeof event), expected);
        if (row == KG_SPLIT_ROW) {
            alerts = posting_bench_alerts(&kg_bench);
            memcpy(&kg_saved_state, alerts, sizeof kg_saved_state);
            kg_refold_bench(test, &kg_bench);
            alerts = posting_bench_alerts(&kg_bench);
            CHECK_EQ_MEM(test, &kg_saved_state, sizeof kg_saved_state, alerts, sizeof *alerts);
        }
    }
    alerts = posting_bench_alerts(&kg_bench);
    memcpy(&kg_saved_state, alerts, sizeof kg_saved_state);
    CHECK(test, posting_bench_restart(&kg_bench));
    alerts = posting_bench_alerts(&kg_bench);
    chan_keys = kg_bench_chan_keys(&kg_bench);
    CHECK_EQ_MEM(test, kg_saved_state.keys, sizeof kg_saved_state.keys, alerts->keys, sizeof alerts->keys);
    CHECK_EQ_U64(test, posting_alerts_unapplied(alerts), chan_keys_unapplied_count(chan_keys));
    CHECK_EQ_U64(test, posting_alerts_active(alerts), 0u);
}

CTEST_SUITE("posting_keys_goes_out",
            {"five_thousand_rows_agree_with_chan_keys", t_five_thousand_rows_agree_with_chan_keys},
            {"real_modules_removed_key_says_not_and_sends_nothing", t_real_modules_removed_key_says_not_and_sends_nothing},
            {"real_modules_brought_back_says_goes_and_sends", t_real_modules_brought_back_says_goes_and_sends},
            {"real_modules_never_set_says_planned_and_sends_nothing", t_real_modules_never_set_says_planned_and_sends_nothing},
            {"real_modules_no_event_working_key_says_planned_and_sends",
             t_real_modules_no_event_working_key_says_planned_and_sends},
            {"real_modules_staff_key_changes_nothing", t_real_modules_staff_key_changes_nothing},
            {"real_modules_replay_1050_key_rows_with_restart", t_real_modules_replay_1050_key_rows_with_restart})

#include <limits.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static publications_book refold_snapshot;

static void test_live_keeps_remote_id_url_and_event_timestamps(ctest_t *test) {
    static const char remote[] = "rem-12345";
    static const char address[] = "https://events.example/post/42";
    editorial_pub_due due = bench_make_due(1, 1, 2, EDITORIAL_MODE_API);
    editorial_pub_live live = {.live_utc = 1797000500, .person = 0, .remote_id_bytes = sizeof remote - 1u,
                               .url_bytes = sizeof address - 1u, .channel = 2,
                               .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 0};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    publications_bench_set_time(1000000);
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    publications_bench_set_time(2500000);
    memcpy(live.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_live(&live, remote, address));
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_I64(test, record->created_us, 1000000);
    CHECK_EQ_I64(test, record->changed_us, 2500000);
    CHECK(test, core_str_eq(publications_remote_id(publications_bench_book(), record), core_str_from_cstr(remote)));
    CHECK(test, core_str_eq(publications_url(publications_bench_book(), record), core_str_from_cstr(address)));
}

static void test_system_confirm_keeps_existing_live_address(ctest_t *test) {
    static const char remote[] = "rem-keep";
    static const char address[] = "https://events.example/keep";
    editorial_pub_due due = bench_make_due(2, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_live first = {.live_utc = 100, .remote_id_bytes = sizeof remote - 1u,
                                .url_bytes = sizeof address - 1u, .channel = 1,
                                .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 0};
    editorial_pub_live confirm = {.live_utc = 200, .channel = 1,
                                  .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(first.pub_id, due.pub_id, 16u);
    memcpy(confirm.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_live(&first, remote, address));
    CHECK(test, bench_fold_live(&confirm, NULL, NULL));
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK_EQ_U64(test, record->confirmed, 1u);
    CHECK(test, core_str_eq(publications_remote_id(publications_bench_book(), record), core_str_from_cstr(remote)));
    CHECK(test, core_str_eq(publications_url(publications_bench_book(), record), core_str_from_cstr(address)));
}

static void test_failed_keeps_outcome_and_reason_text(ctest_t *test) {
    static const char reason[] = "upstream returned 422 invalid payload";
    editorial_pub_due due = bench_make_due(3, 1, 4, EDITORIAL_MODE_API);
    editorial_pub_failed failed = {.person = 0, .http_status = 422, .error_bytes = sizeof reason - 1u,
                                   .channel = 4, .outcome = 5, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .retryable = 0};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    publications_bench_set_time(INT64_MIN);
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(failed.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_failed(&failed, reason));
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, record->http_status, 422u);
    CHECK_EQ_U64(test, record->outcome, 5u);
    CHECK_EQ_I64(test, record->changed_us, INT64_MIN);
    CHECK(test, core_str_eq(publications_text(publications_bench_book(), record), core_str_from_cstr(reason)));
}

static void test_worker_flight_actor_maps_to_pub_worker(ctest_t *test) {
    editorial_pub_due due = bench_make_due(4, 1, 5, EDITORIAL_MODE_DESK);
    editorial_pub_in_flight flight = {.call_seq = 77, .deadline_utc = 900, .call = 9, .attempt = 1,
                                      .channel = 5, .actor = EDITORIAL_FLIGHT_ACTOR_WORKER};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&due));
    memcpy(flight.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_in_flight(&flight));
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_IN_FLIGHT_STATE);
    CHECK_EQ_U64(test, record->actor, EDITORIAL_PUB_ACTOR_WORKER);
}

static void test_fold_ignores_live_to_failed_and_unknown_to_due(ctest_t *test) {
    editorial_pub_due live_due = bench_make_due(5, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due unk_due = bench_make_due(6, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_failed bad_fail = {.http_status = 500, .channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&live_due, EDITORIAL_PUB_LIVE_STATE, 0));
    CHECK(test, bench_seed_to_state(&unk_due, EDITORIAL_PUB_UNKNOWN_STATE, 0));
    memcpy(bad_fail.pub_id, live_due.pub_id, 16u);
    CHECK(test, bench_fold_failed(&bad_fail, NULL));
    CHECK(test, bench_fold_due(&unk_due));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), live_due.pub_id)->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), unk_due.pub_id)->state, EDITORIAL_PUB_UNKNOWN_STATE);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 2u);
}

static void test_fold_waits_person_note_and_manual_start(ctest_t *test) {
    static const char note[] = "ready for operator pack";
    editorial_pub_due due = bench_make_due(7, 1, 6, EDITORIAL_MODE_MANUAL);
    editorial_pub_waits_person wait = {.call_seq = 12, .note_bytes = sizeof note - 1u,
                                       .channel = 6, .reason = EDITORIAL_WAIT_MANUAL};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&due));
    memcpy(wait.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_wait(&wait, note));
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_WAITS_PERSON_STATE);
    CHECK_EQ_U64(test, record->reason, EDITORIAL_WAIT_MANUAL);
    CHECK(test, core_str_eq(publications_text(publications_bench_book(), record), core_str_from_cstr(note)));
}

static void test_refold_rebuilds_identical_state(ctest_t *test) {
    editorial_pub_due first = bench_make_due(8, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_due second = bench_make_due(9, 2, 2, EDITORIAL_MODE_MANUAL);
    editorial_rejected rejected = {.reason = EDITORIAL_REJECTED_FULL};
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&first, EDITORIAL_PUB_LIVE_STATE, 0));
    CHECK(test, bench_seed_to_state(&second, EDITORIAL_PUB_WAITS_PERSON_STATE, 0));
    CHECK(test, bench_fold_event(EDITORIAL_REJECTED, &rejected, sizeof rejected));
    memcpy(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot);
    CHECK_EQ_I64(test, evtest_kit_refold(publications_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot) == 0);
}

static void test_channel_desc_and_channel_set_fold(ctest_t *test) {
    editorial_channel_desc desc = {.channel = 3, .mode = EDITORIAL_MODE_API, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .enabled = 1, .lang_count = 1, .name_bytes = 4};
    editorial_channel_set toggle = {.channel = 3, .mode = EDITORIAL_MODE_API, .enabled = 0, .lang_count = 1,
                                    .name_bytes = 4};
    unsigned char desc_buf[EDITORIAL_CHANNEL_DESC_BYTES + 4];
    unsigned char set_buf[EDITORIAL_CHANNEL_SET_BYTES + 4];
    CHECK(test, publications_bench_open());
    memcpy(desc_buf, &desc, sizeof desc);
    memcpy(desc_buf + sizeof desc, "chan", 4u);
    CHECK(test, bench_fold_event(EDITORIAL_CHANNEL_DESC, desc_buf, sizeof desc_buf));
    CHECK_EQ_U64(test, publications_outcome_class(publications_bench_book(), 3), EDITORIAL_CLASS_LISTING);
    memcpy(set_buf, &toggle, sizeof toggle);
    memcpy(set_buf + sizeof toggle, "chan", 4u);
    CHECK(test, bench_fold_event(EDITORIAL_CHANNEL_SET, set_buf, sizeof set_buf));
    CHECK(test, publications_channel_of(publications_bench_book(), 3) != NULL);
    CHECK_EQ_U64(test, publications_channel_of(publications_bench_book(), 3)->enabled, 0u);
    CHECK_EQ_U64(test, publications_outcome_class(publications_bench_book(), 3), EDITORIAL_CLASS_LISTING);
}

static void test_corrupt_stored_counts_and_lengths_are_clamped(ctest_t *test) {
    const publications_record *record;
    editorial_pub_due due = bench_make_due(10, 1, 1, EDITORIAL_MODE_API);
    CHECK(test, publications_bench_open());
    CHECK(test, bench_fold_due(&due));
    memcpy(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot);
    refold_snapshot.count = UINT32_MAX;
    refold_snapshot.records[0].remote_id_bytes = 9999;
    refold_snapshot.records[0].url_bytes = 9999;
    CHECK(test, publications_bench_preset(&refold_snapshot));
    CHECK_EQ_U64(test, publications_count(publications_bench_book()), 4096u);
    CHECK_EQ_U64(test, publications_free(publications_bench_book()), 0u);
    record = publications_at(publications_bench_book(), 0);
    CHECK_EQ_U64(test, publications_remote_id(publications_bench_book(), record).len, 128u);
    CHECK_EQ_U64(test, publications_url(publications_bench_book(), record).len, 512u);
    CHECK(test, publications_at(publications_bench_book(), 4096) == NULL);
}

typedef struct publications_pending_case { uint16_t want_kind; uint8_t start_state; uint8_t mode; uint8_t op_kind; uint8_t pad[3]; } publications_pending_case;

static void publications_check_pending_once(ctest_t *test, publications_pending_case spec) {
    editorial_pub_due due = bench_make_due(20, 1, 7, spec.mode);
    clock_tick tick = {.at_s = 10, .missed = 0};
    evtest_event tick_ev = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = 1797000010000000};
    publications_pending item = {.time_utc = 1797000010, .deadline_utc = 1797000500, .call_seq = 1,
                                 .attempt = 1, .op_kind = spec.op_kind, .channel = 7, .reason = 2, .actor = 1, .used = 1};
    uint32_t ignored_before;
    ev_head out_head;
    const unsigned char *out_body = NULL;
    CHECK(test, publications_bench_open() && bench_seed_to_state(&due, spec.start_state, 0));
    memcpy(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot);
    memcpy(item.pub_id, due.pub_id, 16u);
    refold_snapshot.pending[0] = item;
    refold_snapshot.pending_count = 1u;
    CHECK(test, publications_bench_preset(&refold_snapshot));
    ignored_before = publications_bench_book()->n_ignored;
    CHECK_EQ_I64(test, evtest_kit_deliver(publications_bench_kit(), &tick_ev), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&publications_bench_kit()->bench), 1u);
    CHECK(test, evtest_output(&publications_bench_kit()->bench, 0, &out_head, &out_body));
    CHECK_EQ_U64(test, out_head.kind, spec.want_kind);
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 0u);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, ignored_before + 1u);
    tick.at_s = 11;
    CHECK_EQ_I64(test, evtest_kit_deliver(publications_bench_kit(), &tick_ev), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&publications_bench_kit()->bench), 0u);
}

static void test_in_flight_wait_allowed_only_for_desk_mode(ctest_t *test) {
    editorial_pub_due desk_due = bench_make_due(18, 1, 7, EDITORIAL_MODE_DESK);
    editorial_pub_due api_due = bench_make_due(19, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_waits_person wait = {.call_seq = 5, .channel = 7, .reason = EDITORIAL_WAIT_CHALLENGE};
    CHECK(test, publications_bench_open() && bench_seed_to_state(&desk_due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    CHECK(test, bench_seed_to_state(&api_due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(wait.pub_id, desk_due.pub_id, 16u);
    CHECK(test, bench_fold_wait(&wait, NULL));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), desk_due.pub_id)->state, 6u);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 0u);
    wait.channel = 1;
    memcpy(wait.pub_id, api_due.pub_id, 16u);
    CHECK(test, bench_fold_wait(&wait, NULL));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), api_due.pub_id)->state, 2u);
    CHECK_EQ_U64(test, publications_bench_book()->n_ignored, 1u);
}

static void test_a_refused_request_is_emitted_once(ctest_t *test) {
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_IN_FLIGHT, 3u, 1u, 1u, {0}});
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_LIVE, 1u, 1u, 2u, {0}});
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_FAILED, 3u, 1u, 3u, {0}});
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_UNKNOWN, 3u, 1u, 4u, {0}});
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_WAITS_PERSON, 2u, 1u, 5u, {0}});
    publications_check_pending_once(test, (publications_pending_case){EDITORIAL_PUB_WAITS_PERSON, 3u, 1u, 5u, {0}});
}

static void test_due_desk_content_wait_allowed_and_wrong_reason_ignored(ctest_t *test) {
    static const char note[] = "desk cannot type post (1 character, first field body_text)";
    editorial_pub_due desk_due = bench_make_due(21, 1, 7, EDITORIAL_MODE_DESK);
    editorial_pub_due bad_due = bench_make_due(22, 1, 7, EDITORIAL_MODE_DESK);
    editorial_pub_waits_person wait = {.note_bytes = sizeof note - 1u, .channel = 7, .reason = 5};
    const publications_record *rec;
    CHECK(test, publications_bench_open() && bench_fold_due(&desk_due));
    memcpy(wait.pub_id, desk_due.pub_id, 16u);
    CHECK(test, bench_fold_wait(&wait, note));
    rec = publications_by_id(publications_bench_book(), desk_due.pub_id);
    CHECK_EQ_U64(test, rec->state, 6u);
    CHECK_EQ_U64(test, rec->reason, 5u);
    CHECK(test, core_str_eq(publications_text(publications_bench_book(), rec), core_str_from_cstr(note)));
    CHECK_EQ_U64(test, publications_bench_book()->pending_count, 0u);
    CHECK(test, bench_fold_due(&bad_due));
    wait.reason = 1u;
    wait.note_bytes = 0u;
    memcpy(wait.pub_id, bad_due.pub_id, 16u);
    CHECK(test, bench_fold_wait(&wait, NULL));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), bad_due.pub_id)->state, 1u);
}

static void test_old_desk_log_folds_and_refolds_identically(ctest_t *test) {
    editorial_pub_due old_due = bench_make_due(23, 1, 7, EDITORIAL_MODE_DESK);
    editorial_pub_in_flight flight = {.call_seq = 3, .attempt = 1, .channel = 7, .actor = 2};
    CHECK(test, publications_bench_open() && bench_fold_due(&old_due));
    memcpy(flight.pub_id, old_due.pub_id, 16u);
    CHECK(test, bench_fold_in_flight(&flight));
    CHECK_EQ_U64(test, publications_by_id(publications_bench_book(), old_due.pub_id)->state, 2u);
    memcpy(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot);
    CHECK_EQ_I64(test, evtest_kit_refold(publications_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&refold_snapshot, publications_bench_book(), sizeof refold_snapshot) == 0);
}

static unsigned char pubfold_buf[sizeof(channels_address) + EDITORIAL_URL_MAX + sizeof(channels_confirmed)];

static bool pubfold_address(const uint8_t pub_id[16], uint8_t channel, const char *url) {
    channels_address event;
    size_t len = strlen(url);
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, 16u);
    memcpy(&event.url_bytes, &len, sizeof event.url_bytes);
    event.channel = channel;
    memcpy(pubfold_buf, &event, sizeof event);
    memcpy(pubfold_buf + sizeof event, url, len);
    return bench_fold_event(CHANNELS_ADDRESS, pubfold_buf, (uint32_t)(sizeof event + len));
}

static bool pubfold_ended_live(const uint8_t pub_id[16], uint8_t channel, const char *remote) {
    channels_ended event;
    size_t len = strlen(remote);
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, 16u);
    event.call = 1u;
    event.operation = CHANNELS_OP_SEND;
    event.attempt = 1u;
    event.channel = channel;
    event.result = CHANNELS_RESULT_LIVE;
    memcpy(&event.remote_id_bytes, &len, sizeof event.remote_id_bytes);
    memcpy(pubfold_buf, &event, sizeof event);
    memcpy(pubfold_buf + sizeof event, remote, len);
    return bench_fold_event(CHANNELS_ENDED, pubfold_buf, (uint32_t)(sizeof event + len));
}

static evtest_rc pubfold_confirmed(const uint8_t pub_id[16], uint8_t channel, const char *remote) {
    channels_confirmed event;
    size_t len = strlen(remote);
    evtest_event delivered;
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, 16u);
    event.confirmed_utc = 1797000600;
    memcpy(&event.remote_id_bytes, &len, sizeof event.remote_id_bytes);
    event.channel = channel;
    memcpy(pubfold_buf, &event, sizeof event);
    memcpy(pubfold_buf + sizeof event, remote, len);
    delivered = (evtest_event){.kind = CHANNELS_CONFIRMED, .len = (uint32_t)(sizeof event + len),
                               .payload = pubfold_buf, .time_us = 1797000000000000, .stored = true};
    return evtest_kit_deliver(publications_bench_kit(), &delivered);
}

static void pubfold_drain_tick(ctest_t *test) {
    clock_tick tick = {.at_s = 10, .missed = 0};
    evtest_event event = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                          .time_us = 1797000010000000};
    CHECK_EQ_I64(test, evtest_kit_deliver(publications_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
}

static void test_address_event_reaches_system_live_publication(ctest_t *test) {
    editorial_pub_due due = bench_make_due(30, 1, 1, EDITORIAL_MODE_API);
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    CHECK(test, pubfold_address(due.pub_id, 1, "https://events.example/post/30"));
    CHECK(test, pubfold_ended_live(due.pub_id, 1, "rem-30"));
    pubfold_drain_tick(test);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, core_str_eq(publications_remote_id(publications_bench_book(), record), core_str_from_cstr("rem-30")));
    CHECK(test, core_str_eq(publications_url(publications_bench_book(), record), core_str_from_cstr("https://events.example/post/30")));
}

static void test_bad_address_event_is_dropped_and_keeps_live_empty(ctest_t *test) {
    editorial_pub_due due = bench_make_due(31, 1, 1, EDITORIAL_MODE_API);
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    CHECK(test, pubfold_address(due.pub_id, 1, "https://events.example/post/31?access_token=abc"));
    CHECK(test, pubfold_ended_live(due.pub_id, 1, "rem-31"));
    pubfold_drain_tick(test);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, publications_url(publications_bench_book(), record).len, 0u);
}

static void test_confirmed_live_fills_address_from_read_back_answer(ctest_t *test) {
    editorial_pub_due due = bench_make_due(32, 1, 1, EDITORIAL_MODE_API);
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_LIVE_STATE, 0));
    CHECK(test, pubfold_address(due.pub_id, 1, "https://events.example/post/32"));
    CHECK_EQ_I64(test, pubfold_confirmed(due.pub_id, 1, "rem-32"), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->confirmed, 1u);
    CHECK(test, core_str_eq(publications_url(publications_bench_book(), record), core_str_from_cstr("https://events.example/post/32")));
}

static void test_confirmed_live_without_address_keeps_stored_address(ctest_t *test) {
    static const char address[] = "https://events.example/keep-33";
    editorial_pub_due due = bench_make_due(33, 1, 1, EDITORIAL_MODE_API);
    editorial_pub_live live = {.live_utc = 100, .remote_id_bytes = 6, .url_bytes = sizeof address - 1u,
                               .channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 0};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    memcpy(live.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_live(&live, "rem-33", address));
    CHECK_EQ_I64(test, pubfold_confirmed(due.pub_id, 1, "rem-33"), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->confirmed, 1u);
    CHECK(test, core_str_eq(publications_url(publications_bench_book(), record), core_str_from_cstr(address)));
}

static uint8_t pubfold_state_after(ctest_t *test, uint8_t from_state, uint8_t result, uint16_t operation) {
    editorial_pub_due due = bench_make_due(34, 1, 1, EDITORIAL_MODE_API);
    channels_ended ended = {.call = 1u, .operation = operation, .channel = 1u, .result = result};
    const publications_record *record;
    CHECK(test, publications_bench_open());
    CHECK(test, bench_seed_to_state(&due, from_state, 0));
    memcpy(ended.pub_id, due.pub_id, 16u);
    CHECK(test, bench_fold_event(CHANNELS_ENDED, &ended, sizeof ended));
    pubfold_drain_tick(test);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    return record == NULL ? 0u : record->state;
}

static uint8_t pubfold_state_after_end(ctest_t *test, uint8_t from_state, uint8_t result) {
    return pubfold_state_after(test, from_state, result, CHANNELS_OP_SEND);
}

static void test_refused_key_leaves_the_publication_waiting(ctest_t *test) {
    CHECK_EQ_U64(test, pubfold_state_after_end(test, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_AUTH_REFUSED),
                 EDITORIAL_PUB_IN_FLIGHT_STATE);
    CHECK_EQ_U64(test, pubfold_state_after_end(test, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_QUEUE_BUSY),
                 EDITORIAL_PUB_IN_FLIGHT_STATE);
    CHECK_EQ_U64(test, pubfold_state_after_end(test, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_CONTENT_REFUSED),
                 EDITORIAL_PUB_FAILED_STATE);
}

static void test_check_settles_an_unknown_publication(ctest_t *test) {
    CHECK_EQ_U64(test, pubfold_state_after(test, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_AUTH_REFUSED, CHANNELS_OP_CHECK),
                 EDITORIAL_PUB_UNKNOWN_STATE);
    CHECK_EQ_U64(test, pubfold_state_after(test, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_CONTENT_REFUSED, CHANNELS_OP_CHECK),
                 EDITORIAL_PUB_FAILED_STATE);
}

static void test_a_refused_send_settles_no_lost_one(ctest_t *test) {
    CHECK_EQ_U64(test, pubfold_state_after(test, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_CONTENT_REFUSED, CHANNELS_OP_SEND),
                 EDITORIAL_PUB_UNKNOWN_STATE);
    CHECK_EQ_U64(test, pubfold_state_after(test, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_CONTENT_REFUSED, CHANNELS_OP_PUBLISH_STEP),
                 EDITORIAL_PUB_UNKNOWN_STATE);
}

static void test_old_log_with_a_failed_refused_key_folds(ctest_t *test) {
    CHECK_EQ_U64(test, pubfold_state_after_end(test, EDITORIAL_PUB_FAILED_STATE, CHANNELS_RESULT_AUTH_REFUSED),
                 EDITORIAL_PUB_FAILED_STATE);
}

static uint32_t pubfold_wakes_of_due(uint32_t post_num) {
    editorial_pub_due due = bench_make_due(post_num, 1u, 1u, EDITORIAL_MODE_DESK);
    evtest_event event = {.kind = EDITORIAL_PUB_DUE, .len = sizeof due, .payload = &due,
                          .time_us = 1797000000000000, .stored = true};
    uint32_t wakes = 0u;
    if (evtest_kit_deliver(publications_bench_kit(), &event) != EVTEST_OK) return 0u;
    for (uint32_t index = 0u; index < evtest_output_count(&publications_bench_kit()->bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (evtest_output(&publications_bench_kit()->bench, index, &head, &payload) && head.kind == EDITORIAL_CLOCK_WAKE) wakes++;
    }
    return evtest_kit_fold_delivery(publications_bench_kit(), &event) == EVTEST_OK ? wakes : 0u;
}

static void test_every_tick_clears_the_pending_wake(ctest_t *test) {
    CHECK(test, publications_bench_open());
    for (uint32_t round = 1u; round <= 3u; round++) {
        clock_tick tick = {.at_s = round * 3600u};
        CHECK_EQ_U64(test, pubfold_wakes_of_due(round), 1u);
        CHECK_EQ_U64(test, publications_bench_book()->wake_s, 1u);
        CHECK(test, bench_fold_event(EDITORIAL_CLOCK_TICK, &tick, sizeof tick));
        CHECK_EQ_U64(test, publications_bench_book()->wake_s, 0u);
    }
}

CTEST_SUITE("publications_fold",
            {"refused_key_leaves_the_publication_waiting", test_refused_key_leaves_the_publication_waiting},
            {"check_settles_an_unknown_publication", test_check_settles_an_unknown_publication},
            {"a_refused_send_settles_no_lost_one", test_a_refused_send_settles_no_lost_one},
            {"old_log_with_a_failed_refused_key_folds", test_old_log_with_a_failed_refused_key_folds},
            {"every_tick_clears_the_pending_wake", test_every_tick_clears_the_pending_wake},
            {"live_keeps_remote_id_url_and_event_timestamps", test_live_keeps_remote_id_url_and_event_timestamps},
            {"due_desk_content_wait_allowed_and_wrong_reason_ignored",
             test_due_desk_content_wait_allowed_and_wrong_reason_ignored},
            {"old_desk_log_folds_and_refolds_identically", test_old_desk_log_folds_and_refolds_identically},
            {"system_confirm_keeps_existing_live_address", test_system_confirm_keeps_existing_live_address},
            {"failed_keeps_outcome_and_reason_text", test_failed_keeps_outcome_and_reason_text},
            {"worker_flight_actor_maps_to_pub_worker", test_worker_flight_actor_maps_to_pub_worker},
            {"fold_ignores_live_to_failed_and_unknown_to_due", test_fold_ignores_live_to_failed_and_unknown_to_due},
            {"fold_waits_person_note_and_manual_start", test_fold_waits_person_note_and_manual_start},
            {"refold_rebuilds_identical_state", test_refold_rebuilds_identical_state},
            {"channel_desc_and_channel_set_fold", test_channel_desc_and_channel_set_fold},
            {"corrupt_stored_counts_and_lengths_are_clamped", test_corrupt_stored_counts_and_lengths_are_clamped},
            {"in_flight_wait_allowed_only_for_desk_mode", test_in_flight_wait_allowed_only_for_desk_mode},
            {"a_refused_request_is_emitted_once", test_a_refused_request_is_emitted_once},
            {"address_event_reaches_system_live_publication", test_address_event_reaches_system_live_publication},
            {"bad_address_event_is_dropped_and_keeps_live_empty", test_bad_address_event_is_dropped_and_keeps_live_empty},
            {"confirmed_live_fills_address_from_read_back_answer",
             test_confirmed_live_fills_address_from_read_back_answer},
            {"confirmed_live_without_address_keeps_stored_address",
             test_confirmed_live_without_address_keeps_stored_address})

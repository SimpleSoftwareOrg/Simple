#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/mediaserve/src/mserve_internal.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { SMALL = 3000, TURNS = 12, MINUTE_MS = 60000, HOUR_MS = 3600000, BAD_FATE = 3, OTHER_UPLOAD = 900 };

static upload_hash part_hash;
static simfs_tap retry_tap;
static uint32_t forced_fate;
static uint64_t fake_now_ms;

static uint32_t custom_fate(const void *context, const unsigned char *hash) {
    (void)context;
    if (memcmp(porter_used.hash, hash, UPLOAD_HASH_BYTES) == 0) return MSERVE_FATE_USED;
    if (memcmp(porter_erased.hash, hash, UPLOAD_HASH_BYTES) == 0) return MSERVE_FATE_ERASED;
    if (memcmp(part_hash.hash, hash, UPLOAD_HASH_BYTES) == 0) return forced_fate;
    return MSERVE_FATE_UNKNOWN;
}

static uint64_t fake_clock_now(void *context) {
    (void)context;
    return fake_now_ms;
}

static const ports_clock_ops_t fake_clock_ops = {.now_ms = fake_clock_now};

static bool start_custom(void) {
    mserve_config config;
    forced_fate = MSERVE_FATE_UNKNOWN;
    if (!porter_start()) return false;
    config = porter_config();
    config.fate.look = custom_fate;
    return mserve_init(&porter_driver, &config);
}

static void record_hash(void) {
    mediakit_digest(porter_content, SMALL, part_hash.hash);
}

static bool there(void) {
    return mediakit_exists(mediakit_hash_name(part_hash.hash));
}

static void t_an_unknown_fate_value_keeps_the_file_owed(ctest_t *test) {
    uint32_t upload;
    CHECK(test, start_custom());
    forced_fate = BAD_FATE;
    porter_mind = PORTER_REFUSES_RECORD;
    upload = porter_loaded(SMALL, 1);
    record_hash();
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_CONFLICT);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, there());
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 1);
    porter_wait(MINUTE_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, there());
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 1);
    forced_fate = MSERVE_FATE_ERASED;
    porter_wait(MINUTE_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !there());
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
}

static porter_client *put_part(uint32_t upload) {
    char storage[32];
    core_buf_t path;
    CORE_BUF_START(&path, storage);
    core_buf_put_str(&path, core_str_from_cstr("/media/"));
    core_buf_put_u64(&path, upload);
    core_buf_put_str(&path, core_str_from_cstr("/0"));
    return porter_put(core_buf_cstr(&path), porter_content, SMALL);
}

static void t_part_writes_in_one_turn_list_at_most_once_on_failure(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    porter_client *one;
    porter_client *two;
    CHECK(test, porter_start());
    first = porter_number(porter_open(SMALL), "\"upload\":");
    second = porter_number(porter_open(SMALL), "\"upload\":");
    CHECK(test, porter_settle(TURNS));
    retry_tap = (simfs_tap){.fail_lists = true};
    mediakit_store.config.files = simfs_tap_port(&retry_tap, mediakit_files());
    mediakit_store.uncounted = true;
    porter_driver.reap.running = true;
    one = put_part(first);
    two = put_part(second);
    CHECK(test, one != NULL && two != NULL);
    porter_turn();
    CHECK_EQ_U64(test, retry_tap.lists, 1);
    CHECK(test, porter_driver.list_failed && porter_driver.reap_soon);
    porter_turn();
    CHECK_EQ_U64(test, retry_tap.lists, 1);
    CHECK_EQ_U64(test, porter_status(one), MEDIA_STATUS_INTERNAL);
    CHECK_EQ_U64(test, porter_status(two), MEDIA_STATUS_INTERNAL);
}

static void arm_due_clearing_and_reap(uint64_t now) {
    porter_driver.uploads.rows[0].stage = MBOOK_STAGE_CLEARING;
    porter_driver.uploads.rows[0].upload = OTHER_UPLOAD;
    porter_driver.uploads.rows[0].since_ms = now;
    porter_driver.jobs[0].finish.stored = 1;
    porter_driver.jobs[0].stored.added = 1;
    porter_driver.jobs[0].wait = 2;
    memcpy(porter_driver.jobs[0].stored.parts[0], part_hash.hash, UPLOAD_HASH_BYTES);
    porter_driver.owed_at_ms = now - MINUTE_MS;
    porter_driver.owed_armed = true;
    porter_driver.reap_retry = true;
    porter_driver.reap_at_ms = now - HOUR_MS;
}

static void t_a_sweep_put_off_by_a_failed_list_retries_after_a_minute(ctest_t *test) {
    uint64_t now;
    CHECK(test, porter_start());
    CHECK(test, porter_settle(TURNS));
    CHECK(test, porter_loaded(SMALL, 1) != 0);
    record_hash();
    CHECK(test, porter_settle(TURNS));
    porter_wait(HOUR_MS);
    now = porter_driver.config.mono.ops->now_ms(porter_driver.config.mono.ctx);
    arm_due_clearing_and_reap(now);
    retry_tap = (simfs_tap){.fail_lists = true};
    mediakit_store.config.files = simfs_tap_port(&retry_tap, mediakit_files());
    mediakit_store.uncounted = true;
    porter_turn();
    CHECK_EQ_U64(test, retry_tap.lists, 1);
    retry_tap.fail_lists = false;
    retry_tap.lists = 0;
    porter_wait(MINUTE_MS - 1);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, retry_tap.lists, 0);
    porter_wait(1);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, retry_tap.lists > 0);
}

static void t_a_failed_list_in_end_stale_does_not_end_a_storing_upload(ctest_t *test) {
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_loaded(SMALL, 1);
    CHECK(test, porter_done(upload) != NULL);
    CHECK(test, porter_settle(1));
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_STORING);
    fake_now_ms = 2 * HOUR_MS;
    porter_driver.config.mono = (ports_clock_t){.ops = &fake_clock_ops};
    porter_driver.uploads.rows[0].since_ms = fake_now_ms;
    memset(&porter_driver.uploads.rows[1], 0, sizeof porter_driver.uploads.rows[1]);
    porter_driver.uploads.rows[1].stage = MBOOK_STAGE_ASKED;
    porter_driver.uploads.rows[1].since_ms = fake_now_ms - HOUR_MS;
    retry_tap = (simfs_tap){.fail_lists = true};
    mediakit_store.config.files = simfs_tap_port(&retry_tap, mediakit_files());
    mediakit_store.uncounted = true;
    porter_turn();
    CHECK_EQ_U64(test, retry_tap.lists, 1);
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_STORING);
    retry_tap.fail_lists = false;
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, porter_book.recorded, 1);
}

static void t_a_clock_set_back_restarts_owed_and_sweep_timers(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_settle(TURNS));
    fake_now_ms = 2 * HOUR_MS;
    porter_driver.config.mono = (ports_clock_t){.ops = &fake_clock_ops};
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(porter_loaded(SMALL, 1)))), MEDIA_STATUS_OK);
    record_hash();
    porter_erased = part_hash;
    porter_driver.reap_retry = true;
    porter_driver.reap_at_ms = fake_now_ms;
    porter_driver.owed_at_ms = fake_now_ms;
    porter_driver.owed_armed = true;
    porter_driver.owed_count = 1;
    memcpy(porter_driver.owed[0].hash, part_hash.hash, UPLOAD_HASH_BYTES);
    porter_driver.owed[0].failed = true;
    fake_now_ms = 1000;
    porter_turn();
    CHECK_EQ_U64(test, porter_driver.owed_at_ms, 1000);
    CHECK_EQ_U64(test, porter_driver.reap_at_ms, 1000);
    fake_now_ms = 1000 + MINUTE_MS;
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !there());
    CHECK_EQ_U64(test, mserve_owed(&porter_driver), 0);
}

static void t_a_clock_set_back_restarts_reap_and_upload_timers(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_settle(TURNS));
    fake_now_ms = 2 * HOUR_MS;
    porter_driver.config.mono = (ports_clock_t){.ops = &fake_clock_ops};
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(porter_loaded(SMALL, 1)))), MEDIA_STATUS_OK);
    record_hash();
    porter_erased = part_hash;
    porter_driver.reap_retry = true;
    porter_driver.reap_at_ms = fake_now_ms;
    porter_driver.uploads.rows[0].stage = MBOOK_STAGE_ASKED;
    porter_driver.uploads.rows[0].since_ms = fake_now_ms;
    fake_now_ms = 1000;
    porter_turn();
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].since_ms, 1000);
    fake_now_ms = 1000 + HOUR_MS - 1;
    CHECK(test, porter_settle(TURNS));
    CHECK(test, there());
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_ASKED);
    fake_now_ms = 1000 + HOUR_MS;
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !there());
    CHECK_EQ_U64(test, porter_driver.uploads.rows[0].stage, MBOOK_STAGE_FREE);
}

static void t_a_store_that_is_not_ready_puts_the_sweep_off_without_turning_at_once(ctest_t *test) {
    media_store *store;
    CHECK(test, porter_start());
    CHECK(test, porter_settle(TURNS));
    store = porter_driver.config.media;
    fake_now_ms = 2 * HOUR_MS;
    porter_driver.config.mono = (ports_clock_t){.ops = &fake_clock_ops};
    porter_driver.reap_retry = true;
    porter_driver.reap_at_ms = fake_now_ms;
    store->ready = false;
    fake_now_ms += HOUR_MS;
    CHECK(test, !mserve_storing(&porter_driver));
    store->ready = true;
    CHECK(test, mserve_storing(&porter_driver));
}

CTEST_SUITE("mserve_retry",
            {"an_unknown_fate_value_keeps_the_file_owed", t_an_unknown_fate_value_keeps_the_file_owed},
            {"part_writes_in_one_turn_list_at_most_once_on_failure", t_part_writes_in_one_turn_list_at_most_once_on_failure},
            {"a_sweep_put_off_by_a_failed_list_retries_after_a_minute", t_a_sweep_put_off_by_a_failed_list_retries_after_a_minute},
            {"a_failed_list_in_end_stale_does_not_end_a_storing_upload", t_a_failed_list_in_end_stale_does_not_end_a_storing_upload},
            {"a_clock_set_back_restarts_owed_and_sweep_timers", t_a_clock_set_back_restarts_owed_and_sweep_timers},
            {"a_clock_set_back_restarts_reap_and_upload_timers", t_a_clock_set_back_restarts_reap_and_upload_timers},
            {"a_store_that_is_not_ready_puts_the_sweep_off_without_turning_at_once",
             t_a_store_that_is_not_ready_puts_the_sweep_off_without_turning_at_once})

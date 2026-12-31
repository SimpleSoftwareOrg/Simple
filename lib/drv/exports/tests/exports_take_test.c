#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/exports/tests/desk.h"

enum { STREAM = 70 };

static export_write good_write(void) {
    return (export_write){.starts = evhost_starts(&desk_host), .stream = STREAM, .case_id = DESK_CASE, .editor = DESK_EDITOR};
}

static void begin(ctest_t *test) {
    desk_reset();
    CHECK(test, desk_start());
}

static void expect_ignored(ctest_t *test, const desk_parcel *parcel) {
    CHECK(test, desk_deliver(parcel));
    CHECK_EQ_U64(test, desk_made, 0);
    CHECK_EQ_U64(test, desk_queued(), 0);
    CHECK_EQ_U64(test, desk_count().files, 0);
}

static void t_a_delivery_that_is_not_ours_is_left_alone(ctest_t *test) {
    export_write write;
    desk_parcel parcel;
    begin(test);
    write = good_write();
    parcel = (desk_parcel){.payload = (const unsigned char *)&write, .len = sizeof write, .system = 1, .kind = KIND_WRITE};
    expect_ignored(test, &parcel);
    parcel.system = 0;
    parcel.kind = KIND_ASK;
    expect_ignored(test, &parcel);
    parcel.kind = KIND_WRITE;
    parcel.again = true;
    expect_ignored(test, &parcel);
    parcel.again = false;
    parcel.len = sizeof write - 1;
    expect_ignored(test, &parcel);
    parcel.payload = NULL;
    expect_ignored(test, &parcel);
}

static void t_a_request_of_an_earlier_start_is_dropped(ctest_t *test) {
    export_write write;
    export_drop drop = {.starts = 0};
    desk_parcel parcel = {.kind = KIND_WRITE};
    begin(test);
    write = good_write();
    write.starts--;
    parcel.payload = (const unsigned char *)&write;
    parcel.len = sizeof write;
    expect_ignored(test, &parcel);
    CHECK(test, desk_export(STREAM, DESK_CASE));
    memcpy(drop.hash, desk.last.hash, sizeof drop.hash);
    parcel = (desk_parcel){.payload = (const unsigned char *)&drop, .len = sizeof drop, .kind = KIND_DROP};
    CHECK(test, desk_deliver(&parcel));
    CHECK_EQ_U64(test, desk_count().files, 1);
    drop.starts = evhost_starts(&desk_host);
    parcel.len = sizeof drop - 1;
    CHECK(test, desk_deliver(&parcel));
    CHECK_EQ_U64(test, desk_count().files, 1);
    parcel.len = sizeof drop;
    CHECK(test, desk_deliver(&parcel));
    CHECK_EQ_U64(test, desk_count().files, 0);
}

static void t_answers_wait_for_a_full_inbox_and_keep_their_order(ctest_t *test) {
    enum { HELD = 1, ALL = DESK_INBOX + HELD + EXPORTS_ANSWERS };
    drv port = exports_driver(&desk_driver);
    begin(test);
    for (uint64_t stream = 1; stream <= ALL; stream++) CHECK(test, desk_write(stream));
    CHECK_EQ_U64(test, desk_queued(), DESK_INBOX);
    CHECK_EQ_U64(test, desk_driver.pending_count, EXPORTS_ANSWERS);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0);
    CHECK(test, desk_write(ALL + 1));
    CHECK_EQ_U64(test, desk_made, ALL);
    for (uint32_t round = 0; round < ALL; round++) {
        CHECK(test, desk_run());
        desk_turn(false);
    }
    CHECK(test, desk_run());
    CHECK_EQ_U64(test, desk.written, ALL);
    CHECK_EQ_U64(test, desk.last.stream, ALL);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
}

static void t_low_space_lets_the_driver_sleep(ctest_t *test) {
    drv port = exports_driver(&desk_driver);
    begin(test);
    for (uint64_t stream = 1; stream <= DESK_INBOX + 2; stream++) CHECK(test, desk_write(stream));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0);
    desk_turn(true);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
    CHECK(test, !port.ops->busy(port.self));
    desk_turn(false);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0);
}

static void expect_refused(ctest_t *test, const exports_config *config) {
    drv port = exports_driver(&desk_driver);
    evhost_delivery delivery = {.system = 0};
    CHECK(test, !exports_init(&desk_driver, config));
    CHECK(test, port.ops->take(port.self, &delivery));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
}

static void t_a_wrong_configuration_does_not_start(ctest_t *test) {
    exports_config config;
    begin(test);
    expect_refused(test, NULL);
    config = desk_config();
    config.host = NULL;
    expect_refused(test, &config);
    config = desk_config();
    config.source.make = NULL;
    expect_refused(test, &config);
    config = desk_config();
    config.mono.ops = NULL;
    expect_refused(test, &config);
    config = desk_config();
    config.kinds.drop_kind = config.kinds.write_kind;
    expect_refused(test, &config);
    config = desk_config();
    config.kinds.system = EV_MAX_SYSTEMS;
    expect_refused(test, &config);
    config = desk_config();
    desk_store.config.part_bytes = EXPORT_BYTES_LIMIT - 1;
    expect_refused(test, &config);
    CHECK(test, !exports_init(NULL, &config));
}

CTEST_SUITE("exports_take",
            {"a_delivery_that_is_not_ours_is_left_alone", t_a_delivery_that_is_not_ours_is_left_alone},
            {"a_request_of_an_earlier_start_is_dropped", t_a_request_of_an_earlier_start_is_dropped},
            {"answers_wait_for_a_full_inbox_and_keep_their_order", t_answers_wait_for_a_full_inbox_and_keep_their_order},
            {"low_space_lets_the_driver_sleep", t_low_space_lets_the_driver_sleep},
            {"a_wrong_configuration_does_not_start", t_a_wrong_configuration_does_not_start})

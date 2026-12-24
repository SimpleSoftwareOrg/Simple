#include "ctest/ctest.h"
#include "lib/drv/boxout/tests/boxkit.h"

enum { ROOMY = BOXKIT_DISK_BYTES, SMALL_LIMIT = 10 };

static boxout_stream other_of(boxout_stream stream) {
    return stream == BOXOUT_OUTPUT ? BOXOUT_ERRORS : BOXOUT_OUTPUT;
}

static void t_bytes_come_back_in_order_for_both_streams(ctest_t *test) {
    static const size_t pieces[] = {1, 7, 4096, 65536, 262143, 262144, 262145, 307200, 1};
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    for (size_t place = 0; place < sizeof pieces / sizeof pieces[0]; place++) {
        for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
            size_t count = pieces[stream == BOXOUT_OUTPUT ? place : sizeof pieces / sizeof pieces[0] - 1u - place];
            boxout_took took = boxkit_add(stream, count, 1);
            CHECK_EQ_U64(test, took.code, BOXOUT_OK);
            CHECK_EQ_U64(test, took.taken, count);
        }
    }
    CHECK(test, boxout_waits(&kit->out));
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, !boxout_waits(&kit->out));
    CHECK(test, boxkit_holds(BOXOUT_OUTPUT, kit->kept[BOXOUT_OUTPUT]));
    CHECK(test, boxkit_holds(BOXOUT_ERRORS, kit->kept[BOXOUT_ERRORS]));
    CHECK_EQ_U64(test, kit->kept[BOXOUT_OUTPUT], kit->kept[BOXOUT_ERRORS]);
}

static void t_a_full_buffer_is_written_at_once(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    CHECK_EQ_U64(test, boxout_room(&kit->out, BOXOUT_ERRORS), BOXOUT_BUFFER_BYTES);
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_ERRORS, BOXOUT_BUFFER_BYTES - 1, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxkit_on_disk(BOXOUT_ERRORS), 0);
    CHECK_EQ_U64(test, boxout_room(&kit->out, BOXOUT_ERRORS), 1);
    CHECK_EQ_U64(test, boxout_room(&kit->out, BOXOUT_OUTPUT), BOXOUT_BUFFER_BYTES);
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_ERRORS, 1, 1).code, BOXOUT_OK);
    CHECK(test, boxkit_holds(BOXOUT_ERRORS, BOXOUT_BUFFER_BYTES));
    CHECK(test, !boxout_waits(&kit->out));
}

static void check_limit(ctest_t *test, boxout_stream stream, uint64_t limit) {
    boxkit *kit = boxkit_disk();
    boxout_stream other = other_of(stream);
    CHECK(test, boxkit_begin(stream == BOXOUT_OUTPUT ? limit : ROOMY, stream == BOXOUT_OUTPUT ? ROOMY : limit));
    CHECK_EQ_U64(test, boxkit_add(stream, (size_t)limit, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxout_dropped(&kit->out, stream), 0);
    CHECK_EQ_U64(test, boxkit_add(stream, 1, 1).code, BOXOUT_LIMIT);
    CHECK_EQ_U64(test, boxkit_add(stream, 5, 1).taken, 5);
    CHECK_EQ_U64(test, boxout_dropped(&kit->out, stream), 6);
    CHECK_EQ_U64(test, boxout_room(&kit->out, stream), BOXOUT_BUFFER_BYTES);
    CHECK_EQ_U64(test, boxkit_add(other, (size_t)limit + 1u, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxout_dropped(&kit->out, other), 0);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, boxkit_holds(stream, limit));
    CHECK(test, boxkit_holds(other, limit + 1u));
}

static void check_one_call_over(ctest_t *test, boxout_stream stream, uint64_t limit) {
    boxkit *kit = boxkit_disk();
    boxout_took took;
    CHECK(test, boxkit_begin(limit, limit));
    took = boxkit_add(stream, (size_t)limit + 1u, 1);
    CHECK_EQ_U64(test, took.code, BOXOUT_LIMIT);
    CHECK_EQ_U64(test, took.taken, limit + 1u);
    CHECK_EQ_U64(test, boxout_dropped(&kit->out, stream), 1);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, boxkit_holds(stream, limit));
}

static void t_the_limit_keeps_what_fits_and_says_so(ctest_t *test) {
    static const uint64_t limits[] = {0, SMALL_LIMIT, BOXOUT_BUFFER_BYTES - 1, BOXOUT_BUFFER_BYTES, BOXOUT_BUFFER_BYTES + SMALL_LIMIT};
    for (size_t place = 0; place < sizeof limits / sizeof limits[0]; place++) {
        for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
            check_limit(test, stream, limits[place]);
            check_one_call_over(test, stream, limits[place]);
        }
    }
}

static void t_a_file_that_is_there_is_continued(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    CHECK_EQ_U64(test, simfs_append_sync(&kit->disk, boxkit_name(BOXOUT_OUTPUT), boxkit_bytes(BOXOUT_OUTPUT, 0, 6).ptr, 6), PORTS_KFS_OK);
    kit->kept[BOXOUT_OUTPUT] = 6;
    CHECK(test, boxkit_begin(SMALL_LIMIT, SMALL_LIMIT));
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_OUTPUT, 2, 1).code, BOXOUT_OK);
    CHECK(test, boxkit_fault(SIMFS_FAULT_TORN_APPEND, 1));
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_OUTPUT, 3, 1).code, BOXOUT_LIMIT);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
    CHECK(test, boxkit_holds(BOXOUT_OUTPUT, SMALL_LIMIT));
}

static void t_wrong_calls_are_refused(ctest_t *test) {
    boxkit *kit = boxkit_disk();
    core_str_t name = boxkit_name(BOXOUT_OUTPUT);
    boxout_config config = {simfs_port(&kit->disk), {name, name}, {SMALL_LIMIT, SMALL_LIMIT}, BOXKIT_WAIT_MS};
    CHECK_EQ_U64(test, boxkit_add(BOXOUT_OUTPUT, 1, 1).code, BOXOUT_REFUSED);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_REFUSED);
    CHECK_EQ_U64(test, boxout_room(&kit->out, BOXOUT_OUTPUT), 0);
    CHECK(test, !boxout_init(&kit->out, &config));
    config.names[BOXOUT_ERRORS] = core_str_from_cstr("a/b");
    CHECK(test, !boxout_init(&kit->out, &config));
    CHECK(test, !boxout_init(&kit->out, NULL));
    CHECK(test, !boxout_init(NULL, &config));
    CHECK(test, boxkit_begin(SMALL_LIMIT, SMALL_LIMIT));
    CHECK_EQ_U64(test, boxout_add(&kit->out, BOXOUT_STREAMS, boxkit_bytes(BOXOUT_OUTPUT, 0, 1), 1).code, BOXOUT_REFUSED);
    CHECK_EQ_U64(test, boxout_add(&kit->out, BOXOUT_OUTPUT, (core_str_t){NULL, 1}, 1).code, BOXOUT_REFUSED);
    CHECK_EQ_U64(test, boxout_add(&kit->out, BOXOUT_OUTPUT, (core_str_t){NULL, 0}, 1).code, BOXOUT_OK);
    CHECK(test, !boxout_waits(&kit->out));
}

CTEST_SUITE("boxout_add_test", {"bytes_come_back_in_order_for_both_streams", t_bytes_come_back_in_order_for_both_streams},
            {"a_full_buffer_is_written_at_once", t_a_full_buffer_is_written_at_once},
            {"the_limit_keeps_what_fits_and_says_so", t_the_limit_keeps_what_fits_and_says_so},
            {"a_file_that_is_there_is_continued", t_a_file_that_is_there_is_continued},
            {"wrong_calls_are_refused", t_wrong_calls_are_refused})

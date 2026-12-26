#include <errno.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_listen/tests/kit.h"

enum { FIRST_HANDLE = 20, WAIT_MS = 17, UNTOUCHED = 77 };

static void init_kit_listener(ctest_t *test, plis_t *listener) {
    posix_listen_kit_reset();
    CHECK(test, plis_init(listener, &posix_listen_k_sys, &k_token));
}

static int64_t backlog_passed(ctest_t *test, plis_t *listener) {
    uint16_t port = 0;
    CHECK_EQ_I64(test, plis_listen(listener, &port), PLIS_OK);
    return K.ev[posix_listen_kit_nth(K_LISTEN, 0)].b;
}

static void fill_to(ctest_t *test, plis_t *listener, uint32_t count) {
    uint32_t slot = UNTOUCHED;
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, plis_accept(listener, &slot), PLIS_OK);
        CHECK_EQ_U64(test, slot, index);
    }
    slot = UNTOUCHED;
    K.nev = 0;
    CHECK_EQ_I64(test, plis_accept(listener, &slot), PLIS_AGAIN);
    CHECK_EQ_U64(test, slot, UNTOUCHED);
    KIT_NOSEQ(test);
}

static void t_a_listener_without_limits_has_four_and_four(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 4);
    fill_to(test, &listener, 4);
    CHECK(test, plis_conn_open(&listener, 3));
    CHECK(test, !plis_conn_open(&listener, 4));
}

static void t_a_listener_of_eight_takes_eight_and_leaves_the_ninth_waiting(ctest_t *test) {
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 8, 16), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 16);
    fill_to(test, &listener, 8);
    CHECK(test, plis_conn_open(&listener, 7));
    CHECK(test, !plis_conn_open(&listener, 8));
    CHECK_EQ_I64(test, plis_close_conn(&listener, 6), PLIS_OK);
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_OK);
    CHECK_EQ_U64(test, slot, 6);
}

static void t_a_listener_of_one_takes_one(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 1, 1), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 1);
    fill_to(test, &listener, 1);
}

static void t_a_limit_outside_its_range_is_refused_and_changes_nothing(ctest_t *test) {
    static const uint32_t wrong[][2] = {{0, 4}, {25, 4}, {4, 0}, {4, 65}, {256, 4}, {4, 257}, {UINT32_MAX, UINT32_MAX}};
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 3, 5), PLIS_OK);
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_I64(test, plis_set_limits(&listener, wrong[index][0], wrong[index][1]), PLIS_ARG);
    }
    CHECK_EQ_I64(test, plis_set_limits(NULL, 4, 4), PLIS_ARG);
    KIT_NOSEQ(test);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 5);
    fill_to(test, &listener, 3);
}

static void t_limits_are_refused_while_listening_and_kept_over_a_close(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 6, 9), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 9);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 2, 2), PLIS_ARG);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
    K.nev = 0;
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 9);
    fill_to(test, &listener, 6);
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 4);
    fill_to(test, &listener, 4);
}

static void t_two_listeners_keep_their_own_limits(ctest_t *test) {
    plis_t wide;
    plis_t narrow;
    init_kit_listener(test, &wide);
    CHECK(test, plis_init(&narrow, &posix_listen_k_sys, &k_token));
    CHECK_EQ_I64(test, plis_set_limits(&wide, 8, 16), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &narrow), 4);
    fill_to(test, &narrow, 4);
}

static void t_a_wait_over_eight_connections_watches_nine_handles(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 8, 16), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 16);
    fill_to(test, &listener, 8);
    CHECK_EQ_I64(test, plis_wait(&listener, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 9);
    CHECK_EQ_I64(test, K.wait_fds[0], K_LFD);
    CHECK_EQ_I64(test, K.wait_fds[8], FIRST_HANDLE + 7);
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER | 255u, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 9);
}

static void t_the_fifth_connection_and_the_listener_have_own_watch_bits(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 8, 16), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 16);
    fill_to(test, &listener, 8);
    CHECK_EQ_I64(test, plis_wait_some(&listener, 1u << 4, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 1);
    CHECK_EQ_I64(test, K.wait_fds[0], FIRST_HANDLE + 4);
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 1);
    CHECK_EQ_I64(test, K.wait_fds[0], K_LFD);
}

static void t_closing_a_listener_of_eight_closes_all_nine_handles(ctest_t *test) {
    plis_t listener;
    int64_t closed[10];
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 8, 16), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 16);
    fill_to(test, &listener, 8);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
    CHECK_EQ_U64(test, kit_closed(closed, 10), 9);
    CHECK_EQ_I64(test, closed[7], FIRST_HANDLE + 7);
    CHECK_EQ_I64(test, closed[8], K_LFD);
    CHECK(test, !plis_conn_open(&listener, 7));
}

static void take_twenty_four(ctest_t *test, plis_t *listener) {
    init_kit_listener(test, listener);
    CHECK_EQ_I64(test, plis_set_limits(listener, 24, 64), PLIS_OK);
    CHECK_EQ_I64(test, backlog_passed(test, listener), 64);
    fill_to(test, listener, 24);
}

static void t_the_fifth_waits_without_the_call(ctest_t *test) {
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 4);
    fill_to(test, &listener, 4);
    CHECK(test, !plis_conn_open(&listener, 4));
    CHECK_EQ_I64(test, plis_close_conn(&listener, 2), PLIS_OK);
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_OK);
    CHECK_EQ_U64(test, slot, 2);
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_AGAIN);
}

static void t_the_twenty_fifth_waits_for_a_free_place(ctest_t *test) {
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    take_twenty_four(test, &listener);
    CHECK(test, plis_conn_open(&listener, 23));
    CHECK(test, !plis_conn_open(&listener, 24));
    CHECK_EQ_I64(test, plis_close_conn(&listener, 17), PLIS_OK);
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_OK);
    CHECK_EQ_U64(test, slot, 17);
    slot = UNTOUCHED;
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_AGAIN);
    CHECK_EQ_U64(test, slot, UNTOUCHED);
}

static void t_every_place_of_twenty_four_is_used_again(ctest_t *test) {
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    take_twenty_four(test, &listener);
    for (uint32_t index = 0; index < 24; index++) {
        CHECK_EQ_I64(test, plis_close_conn(&listener, index), PLIS_OK);
        CHECK(test, !plis_conn_open(&listener, index));
        CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_OK);
        CHECK_EQ_U64(test, slot, index);
    }
}

static void t_a_full_wait_watches_twenty_five_handles(ctest_t *test) {
    plis_t listener;
    take_twenty_four(test, &listener);
    CHECK_EQ_I64(test, plis_wait(&listener, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 25);
    CHECK_EQ_I64(test, K.wait_fds[0], K_LFD);
    for (uint32_t index = 0; index < 24; index++) {
        CHECK_EQ_I64(test, K.wait_fds[index + 1], (int64_t)FIRST_HANDLE + index);
    }
}

static void t_a_slow_connection_left_out_is_not_watched(ctest_t *test) {
    plis_t listener;
    uint32_t watch = PLIS_WATCH_LISTENER | (0x00FFFFFFu & ~(1u << 9));
    take_twenty_four(test, &listener);
    CHECK_EQ_I64(test, plis_wait_some(&listener, watch, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 24);
    CHECK_EQ_I64(test, K.wait_fds[0], K_LFD);
    CHECK_EQ_I64(test, K.wait_fds[1], FIRST_HANDLE);
    CHECK_EQ_I64(test, K.wait_fds[9], FIRST_HANDLE + 8);
    CHECK_EQ_I64(test, K.wait_fds[10], FIRST_HANDLE + 10);
    CHECK_EQ_I64(test, K.wait_fds[23], FIRST_HANDLE + 23);
    for (size_t index = 0; index < K.wait_n; index++) {
        CHECK(test, K.wait_fds[index] != FIRST_HANDLE + 9);
    }
}

static void t_each_bit_names_one_handle(ctest_t *test) {
    plis_t listener;
    take_twenty_four(test, &listener);
    for (uint32_t index = 0; index < 24; index++) {
        CHECK_EQ_I64(test, plis_wait_some(&listener, 1u << index, WAIT_MS), PLIS_OK);
        CHECK_EQ_U64(test, K.wait_n, 1);
        CHECK_EQ_I64(test, K.wait_fds[0], (int64_t)FIRST_HANDLE + index);
    }
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER, WAIT_MS), PLIS_OK);
    CHECK_EQ_U64(test, K.wait_n, 1);
    CHECK_EQ_I64(test, K.wait_fds[0], K_LFD);
    K.wait.v[0] = 0;
    CHECK_EQ_I64(test, plis_wait_some(&listener, 0xFE000000u, WAIT_MS), PLIS_AGAIN);
    CHECK_EQ_U64(test, K.wait_n, 0);
}

static void t_closing_twenty_four_closes_twenty_five_handles(ctest_t *test) {
    plis_t listener;
    int64_t closed[26];
    take_twenty_four(test, &listener);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
    CHECK_EQ_U64(test, kit_closed(closed, 26), 25);
    for (uint32_t index = 0; index < 24; index++) {
        CHECK_EQ_I64(test, closed[index], (int64_t)FIRST_HANDLE + index);
    }
    CHECK_EQ_I64(test, closed[24], K_LFD);
    CHECK(test, !plis_conn_open(&listener, 23));
}

static void t_limits_outside_the_larger_room_change_nothing(ctest_t *test) {
    plis_t listener;
    init_kit_listener(test, &listener);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 24, 64), PLIS_OK);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 25, 64), PLIS_ARG);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 24, 65), PLIS_ARG);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 0, 64), PLIS_ARG);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 24, 0), PLIS_ARG);
    KIT_NOSEQ(test);
    CHECK_EQ_I64(test, backlog_passed(test, &listener), 64);
    CHECK_EQ_I64(test, plis_set_limits(&listener, 1, 1), PLIS_ARG);
    fill_to(test, &listener, 24);
}

static void t_the_room_and_the_defaults_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, PLIS_MAX_CONN, 4);
    CHECK_EQ_I64(test, PLIS_BACKLOG, 4);
    CHECK_EQ_I64(test, PLIS_ROOM_CONN, 24);
    CHECK_EQ_I64(test, PLIS_ROOM_BACKLOG, 64);
    CHECK_EQ_I64(test, PLIS_WATCH_LISTENER, 16777216);
    CHECK_EQ_U64(test, sizeof(plis_t), 128);
}

CTEST_SUITE("posix_listen_limits",
            {"a_listener_without_limits_has_four_and_four", t_a_listener_without_limits_has_four_and_four},
            {"a_listener_of_eight_takes_eight_and_leaves_the_ninth_waiting",
             t_a_listener_of_eight_takes_eight_and_leaves_the_ninth_waiting},
            {"a_listener_of_one_takes_one", t_a_listener_of_one_takes_one},
            {"a_limit_outside_its_range_is_refused_and_changes_nothing",
             t_a_limit_outside_its_range_is_refused_and_changes_nothing},
            {"limits_are_refused_while_listening_and_kept_over_a_close",
             t_limits_are_refused_while_listening_and_kept_over_a_close},
            {"two_listeners_keep_their_own_limits", t_two_listeners_keep_their_own_limits},
            {"a_wait_over_eight_connections_watches_nine_handles", t_a_wait_over_eight_connections_watches_nine_handles},
            {"the_fifth_connection_and_the_listener_have_own_watch_bits",
             t_the_fifth_connection_and_the_listener_have_own_watch_bits},
            {"closing_a_listener_of_eight_closes_all_nine_handles",
             t_closing_a_listener_of_eight_closes_all_nine_handles},
            {"the_fifth_waits_without_the_call", t_the_fifth_waits_without_the_call},
            {"the_twenty_fifth_waits_for_a_free_place", t_the_twenty_fifth_waits_for_a_free_place},
            {"every_place_of_twenty_four_is_used_again", t_every_place_of_twenty_four_is_used_again},
            {"a_full_wait_watches_twenty_five_handles", t_a_full_wait_watches_twenty_five_handles},
            {"a_slow_connection_left_out_is_not_watched", t_a_slow_connection_left_out_is_not_watched},
            {"each_bit_names_one_handle", t_each_bit_names_one_handle},
            {"closing_twenty_four_closes_twenty_five_handles", t_closing_twenty_four_closes_twenty_five_handles},
            {"limits_outside_the_larger_room_change_nothing", t_limits_outside_the_larger_room_change_nothing},
            {"the_room_and_the_defaults_are_pinned", t_the_room_and_the_defaults_are_pinned})

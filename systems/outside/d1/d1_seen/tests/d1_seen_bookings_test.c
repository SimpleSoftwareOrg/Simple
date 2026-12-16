#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

enum { PUT_US = 5000000, PAGE_GO = 40, TEXT_BYTES = 8 };

static d1_seen_rows loose;
static outside_venue_venue venue;
static const int64_t again_us = (int64_t)D1_SEEN_AGAIN_S * 1000000;
static const int64_t full_us = (int64_t)D1_SEEN_FULL_EVERY_S * 1000000;
static const unsigned char guest[TEXT_BYTES + 1] = "AB000111";

static reservations_core core_of(uint32_t number) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    core.reservation[D1_ID_BYTES - 2] = (uint8_t)(number >> 8);
    core.reservation[D1_ID_BYTES - 1] = (uint8_t)number;
    core.event[0] = 1;
    core.table[0] = 'K';
    core.created_utc = 1800000000;
    core.updated_utc = 1800000007;
    core.party = 3;
    core.status = RESERVATIONS_STATUS_ACTIVE;
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE;
    core.name_bytes = 2;
    core.phone_bytes = TEXT_BYTES - 2;
    return core;
}

static ev_bytes texts_of(uint32_t length) { return (ev_bytes){.bytes = guest, .len = length}; }

static void put(uint32_t number) {
    ev_head head = {.time_us = PUT_US};
    reservations_core core = core_of(number);
    d1_seen_rows_on_put_resv(&loose, &head, &core, texts_of(TEXT_BYTES));
}

static void venue_holds(uint32_t number) {
    reservations_core core = core_of(number);
    memset(&venue, 0, sizeof venue);
    venue.reservations.records[0].flags = OUTSIDE_VENUE_RECORD_USED | OUTSIDE_VENUE_RECORD_SEEN;
    memcpy(&venue.reservations.records[0].core, &core, sizeof venue.reservations.records[0].core);
}

static void venue_set(uint32_t number, uint16_t phone_bytes) {
    ev_head head = {.time_us = PUT_US};
    reservations_core core = core_of(number);
    core.phone_bytes = phone_bytes;
    d1_seen_rows_on_resv_set(&loose, &head, &core, texts_of(2u + phone_bytes));
}

static bool same_at(uint32_t number, int64_t now_us) {
    d1_seen_view view = {.rows = &loose, .venue = &venue, .now_us = now_us};
    reservations_core core = core_of(number);
    d1_seen_resv row = {.core = &core, .texts = texts_of(TEXT_BYTES)};
    return d1_seen_booking_same(&view, &row);
}

static void settled(void) {
    memset(&loose, 0, sizeof loose);
    put(7);
    venue_set(7, TEXT_BYTES - 2);
    venue_holds(7);
}

static void t_a_reservation_is_the_same_only_as_put_and_as_held(ctest_t *test) {
    int64_t later = PUT_US + again_us;
    settled();
    CHECK(test, same_at(7, later));
    CHECK(test, !same_at(8, later));
    venue.reservations.records[0].core.party = 4;
    CHECK(test, !same_at(7, later));
    CHECK(test, same_at(7, later - 1));
    CHECK(test, !same_at(7, PUT_US - 1));
    venue_holds(8);
    CHECK(test, !same_at(7, later));
    venue_holds(7);
    loose.full[D1_SEEN_BOOKING] = 1;
    CHECK(test, !same_at(7, later - 1));
}

static void t_a_text_venue_refused_is_not_taken(ctest_t *test) {
    int64_t later = PUT_US + again_us;
    settled();
    venue_set(7, 0);
    CHECK(test, !same_at(7, later));
    CHECK(test, same_at(7, later - 1));
    put(7);
    CHECK(test, !same_at(7, later));
    venue_set(7, TEXT_BYTES - 2);
    CHECK(test, same_at(7, later));
    put(7);
    CHECK(test, same_at(7, later));
}

static void t_what_venue_said_before_the_first_put_counts(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    venue_set(7, TEXT_BYTES - 2);
    venue_holds(7);
    CHECK_EQ_U64(test, loose.booking_count, 1);
    CHECK(test, !same_at(7, PUT_US));
    put(7);
    CHECK(test, same_at(7, PUT_US + again_us));
}

static void t_another_cancel_time_is_a_change(ctest_t *test) {
    ev_head head = {.time_us = PUT_US};
    reservations_cancelled cancelled = {.cancelled_utc = 1800000100};
    reservations_core core = core_of(7);
    settled();
    memcpy(cancelled.reservation, core.reservation, D1_ID_BYTES);
    d1_seen_rows_on_put_cancelled(&loose, &head, &cancelled);
    CHECK(test, !same_at(7, PUT_US));
    put(7);
    CHECK(test, same_at(7, PUT_US));
}

static void t_a_dropped_or_removed_reservation_is_forgotten(ctest_t *test) {
    ev_head head = {.time_us = PUT_US};
    reservations_removal gone;
    reservations_core core = core_of(2);
    memset(&loose, 0, sizeof loose);
    for (uint32_t number = 5; number >= 1; number--) put(number);
    memcpy(gone.reservation, core.reservation, D1_ID_BYTES);
    d1_seen_rows_on_resv_drop(&loose, &head, &gone);
    CHECK_EQ_U64(test, loose.booking_count, 4);
    CHECK(test, d1_seen_booking_find(&loose, gone.reservation) == NULL);
    d1_seen_rows_on_resv_removed(&loose, &head, &gone);
    CHECK_EQ_U64(test, loose.booking_count, 4);
    core = core_of(5);
    memcpy(gone.reservation, core.reservation, D1_ID_BYTES);
    d1_seen_rows_on_resv_removed(&loose, &head, &gone);
    CHECK_EQ_U64(test, loose.booking_count, 3);
    for (uint32_t place = 1; place < loose.booking_count; place++) {
        CHECK(test, memcmp(loose.bookings[place - 1u].ident, loose.bookings[place].ident, D1_ID_BYTES) < 0);
    }
}

static void t_a_reservation_past_the_table_is_always_put(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    for (uint32_t number = 1; number <= D1_SEEN_BOOKINGS + 1u; number++) put(number);
    CHECK_EQ_U64(test, loose.booking_count, D1_SEEN_BOOKINGS);
    venue_holds(D1_SEEN_BOOKINGS + 1u);
    CHECK(test, same_at(D1_SEEN_BOOKINGS, PUT_US));
    CHECK(test, !same_at(D1_SEEN_BOOKINGS + 1u, PUT_US));
}

static void page(uint16_t number, uint16_t rows, uint8_t outcome, int64_t time_us) {
    ev_head head = {.time_us = time_us, .seq = PAGE_GO};
    d1_arg_page arg = {.page = number};
    d1_done_page done = {.rows = rows, .readers = loose.readers};
    outcall_go sent = {.operation = D1_OP_RESV_ALL};
    outcall_result result = {.go_seq = PAGE_GO, .outcome = outcome};
    memcpy(sent.arg, &arg, sizeof arg);
    memcpy(result.done_arg, &done, sizeof done);
    d1_seen_rows_on_go(&loose, &head, &sent);
    d1_seen_rows_on_result(&loose, &head, &result);
}

static void t_a_full_listing_of_reservations_ends_with_its_last_page(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    page(0, D1_SEEN_BOOKING_PAGE, OUTCALL_OUTCOME_OK, PUT_US);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_BOOKING], 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 0);
    page(1, 3, OUTCALL_OUTCOME_OK, PUT_US + 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], PUT_US + 1);
    page(0, 3, OUTCALL_OUTCOME_OK, PUT_US + full_us);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_BOOKING], 0);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], PUT_US + 1);
    page(0, 0, OUTCALL_OUTCOME_TIMEOUT, PUT_US + 1 + full_us);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_BOOKING], 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_BOOKING], 0);
}

static void t_an_overflow_of_events_is_left_to_the_events(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    loose.overflow = 1;
    loose.full_at_us[D1_SEEN_BOOKING] = PUT_US;
    page(0, 3, OUTCALL_OUTCOME_OK, PUT_US + 1);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_BOOKING], 0);
    CHECK_EQ_U64(test, loose.overflow, 1);
}

CTEST_SUITE("d1_seen_bookings",
            {"a_reservation_is_the_same_only_as_put_and_as_held", t_a_reservation_is_the_same_only_as_put_and_as_held},
            {"a_text_venue_refused_is_not_taken", t_a_text_venue_refused_is_not_taken},
            {"what_venue_said_before_the_first_put_counts", t_what_venue_said_before_the_first_put_counts},
            {"another_cancel_time_is_a_change", t_another_cancel_time_is_a_change},
            {"a_dropped_or_removed_reservation_is_forgotten", t_a_dropped_or_removed_reservation_is_forgotten},
            {"a_reservation_past_the_table_is_always_put", t_a_reservation_past_the_table_is_always_put},
            {"a_full_listing_of_reservations_ends_with_its_last_page",
             t_a_full_listing_of_reservations_ends_with_its_last_page},
            {"an_overflow_of_events_is_left_to_the_events", t_an_overflow_of_events_is_left_to_the_events})

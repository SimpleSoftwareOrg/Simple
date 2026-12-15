#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_reservations.h"

static void calendar_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SET, 272);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_NAMED, 273);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SLUGGED, 274);
    CHECK_EQ_U64(test, OLD_CAL_BRAND_SET, 275);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_REMOVED, 276);
    CHECK_EQ_U64(test, OLD_CAL_REJECTED, 277);
    CHECK_EQ_U64(test, OLD_CAL_EVENT_SERIES_SET, 278);
    CHECK_EQ_U64(test, OLD_CAL_SERIES_SET, 279);
    CHECK_EQ_U64(test, OLD_CAL_SERIES_REMOVED, 280);
    CHECK_EQ_U64(test, OLD_CAL_TEXT, 56);
}

static void calendar_structs(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_cal_event_core_t), 40);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, start_utc), 16);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, end_utc), 24);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, brand), 32);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, extra_brands), 33);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, status), 34);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, kind), 35);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, flags), 36);
    CHECK_EQ_U64(test, offsetof(old_cal_event_core_t, reserved), 37);
    CHECK_EQ_U64(test, sizeof(old_cal_event_text_t), 72);
    CHECK_EQ_U64(test, offsetof(old_cal_event_text_t, text), 16);
    CHECK_EQ_U64(test, sizeof(old_cal_brand_t), 72);
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, reserved), 1);
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, name), 4);
    CHECK_EQ_U64(test, offsetof(old_cal_brand_t, url_base), 32);
    CHECK_EQ_U64(test, sizeof(old_cal_event_id_t), 16);
    CHECK_EQ_U64(test, sizeof(old_cal_rejected_t), 24);
    CHECK_EQ_U64(test, offsetof(old_cal_rejected_t, reason), 16);
    CHECK_EQ_U64(test, sizeof(old_cal_event_series_t), 32);
    CHECK_EQ_U64(test, offsetof(old_cal_event_series_t, series), 16);
    CHECK_EQ_U64(test, sizeof(old_cal_series_t), 72);
    CHECK_EQ_U64(test, offsetof(old_cal_series_t, name), 16);
    CHECK_EQ_U64(test, sizeof(old_cal_series_id_t), 16);
}

static void people_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_PEOPLE_ADD, 512);
    CHECK_EQ_U64(test, OLD_PEOPLE_RENAME, 513);
    CHECK_EQ_U64(test, OLD_PEOPLE_SET_EMAIL, 514);
    CHECK_EQ_U64(test, OLD_PEOPLE_REMOVE, 515);
    CHECK_EQ_U64(test, OLD_PEOPLE_ADDED, 576);
    CHECK_EQ_U64(test, OLD_PEOPLE_NAMED, 577);
    CHECK_EQ_U64(test, OLD_PEOPLE_EMAIL_SET, 578);
    CHECK_EQ_U64(test, OLD_PEOPLE_REMOVED, 579);
    CHECK_EQ_U64(test, OLD_PEOPLE_REJECTED, 580);
    CHECK_EQ_U64(test, OLD_PEOPLE_VERSION, 1);
    CHECK_EQ_U64(test, sizeof(old_people_text_t), 72);
    CHECK_EQ_U64(test, offsetof(old_people_text_t, reserved), 4);
    CHECK_EQ_U64(test, offsetof(old_people_text_t, text), 8);
    CHECK_EQ_U64(test, sizeof(old_people_ref_t), 8);
    CHECK_EQ_U64(test, offsetof(old_people_ref_t, reserved), 4);
    CHECK_EQ_U64(test, sizeof(old_people_rejected_t), 12);
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, holder), 4);
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, reason), 10);
    CHECK_EQ_U64(test, offsetof(old_people_rejected_t, reserved), 11);
}

static void reservations_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_RESV_PUT, 1024);
    CHECK_EQ_U64(test, OLD_RESV_FAIL, 1031);
    CHECK_EQ_U64(test, OLD_RESV_SET, 1088);
    CHECK_EQ_U64(test, OLD_RESV_CANCELLED_AT, 1089);
    CHECK_EQ_U64(test, OLD_RESV_TEXT_SET, 1090);
    CHECK_EQ_U64(test, OLD_RESV_REMOVED, 1091);
    CHECK_EQ_U64(test, OLD_RESV_CHANGED_OUTSIDE, 1092);
    CHECK_EQ_U64(test, OLD_RESV_REQUESTED, 1093);
    CHECK_EQ_U64(test, OLD_RESV_REQUEST_TEXT_SET, 1094);
    CHECK_EQ_U64(test, OLD_RESV_APPLIED, 1095);
    CHECK_EQ_U64(test, OLD_RESV_FAILED, 1096);
    CHECK_EQ_U64(test, OLD_RESV_CHANGE_FORGOTTEN, 1097);
    CHECK_EQ_U64(test, OLD_RESV_REJECTED, 1098);
}

static void reservations_core(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_core_t), 72);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, event), 16);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, table), 32);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, created_utc), 48);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, updated_utc), 56);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, arrival_min), 64);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, party), 66);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, status), 67);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, lang), 68);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, texts), 70);
    CHECK_EQ_U64(test, offsetof(old_resv_core_t, reserved), 71);
    CHECK_EQ_U64(test, sizeof(old_resv_cancelled_t), 24);
    CHECK_EQ_U64(test, offsetof(old_resv_cancelled_t, cancelled_utc), 16);
    CHECK_EQ_U64(test, sizeof(old_resv_id_t), 16);
    CHECK_EQ_U64(test, sizeof(old_resv_outside_t), 32);
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, updated_utc), 16);
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, fields), 24);
    CHECK_EQ_U64(test, offsetof(old_resv_outside_t, reserved), 25);
    CHECK_EQ_U64(test, sizeof(old_resv_change_id_t), 8);
    CHECK_EQ_U64(test, offsetof(old_resv_change_id_t, reserved), 4);
}

static void reservations_request(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_request_t), 72);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, event), 16);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, table), 32);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, at_utc), 48);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, person), 56);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, change), 60);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, arrival_min), 64);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, kind), 66);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, fields), 67);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, party), 68);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, texts), 69);
    CHECK_EQ_U64(test, offsetof(old_resv_request_t, lang), 70);
}

static void reservations_outcomes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_resv_outcome_t), 72);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, kind), 4);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, fields), 5);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, texts), 6);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, applies), 7);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, resv), 8);
    CHECK_EQ_U64(test, offsetof(old_resv_outcome_t, reason), 24);
    CHECK_EQ_U64(test, sizeof(old_resv_rejected_t), 24);
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, change), 16);
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, command), 20);
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, reason), 22);
    CHECK_EQ_U64(test, offsetof(old_resv_rejected_t, field), 23);
    CHECK_EQ_U64(test, sizeof(old_resv_part_t), 72);
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, field), 16);
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, part), 17);
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, parts), 18);
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, length), 19);
    CHECK_EQ_U64(test, offsetof(old_resv_part_t, text), 20);
}

static void t_vendored_layouts_equal_old_headers(ctest_t *test) {
    calendar_kinds(test);
    calendar_structs(test);
    people_layouts(test);
    reservations_kinds(test);
    reservations_core(test);
    reservations_request(test);
    reservations_outcomes(test);
}

CTEST_SUITE("venue_layout", {"vendored_layouts_equal_old_headers", t_vendored_layouts_equal_old_headers})

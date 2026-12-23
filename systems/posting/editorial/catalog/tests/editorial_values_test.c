#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { PAYLOAD_CAP = 224 + 8192 + 1 };

static unsigned char payload[PAYLOAD_CAP];

static void t_states_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_POST_DRAFT, 1);
    CHECK_EQ_U64(test, EDITORIAL_POST_STALE_STATE, 2);
    CHECK_EQ_U64(test, EDITORIAL_POST_APPROVED_STATE, 3);
    CHECK_EQ_U64(test, EDITORIAL_POST_SCHEDULED_STATE, 4);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECTED_STATE, 5);
    CHECK_EQ_U64(test, EDITORIAL_POST_WITHDRAWN_STATE, 6);
    CHECK_EQ_U64(test, EDITORIAL_PUB_DUE_STATE, 1);
    CHECK_EQ_U64(test, EDITORIAL_PUB_IN_FLIGHT_STATE, 2);
    CHECK_EQ_U64(test, EDITORIAL_PUB_LIVE_STATE, 3);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FAILED_STATE, 4);
    CHECK_EQ_U64(test, EDITORIAL_PUB_UNKNOWN_STATE, 5);
    CHECK_EQ_U64(test, EDITORIAL_PUB_WAITS_PERSON_STATE, 6);
}

static void t_actors_modes_classes_and_image_rules(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_ORIGIN_SYSTEM, 1);
    CHECK_EQ_U64(test, EDITORIAL_ORIGIN_PERSON, 2);
    CHECK_EQ_U64(test, EDITORIAL_FLIGHT_ACTOR_SYSTEM, 1);
    CHECK_EQ_U64(test, EDITORIAL_FLIGHT_ACTOR_WORKER, 2);
    CHECK_EQ_U64(test, EDITORIAL_PUB_ACTOR_SYSTEM, 1);
    CHECK_EQ_U64(test, EDITORIAL_PUB_ACTOR_PERSON, 2);
    CHECK_EQ_U64(test, EDITORIAL_PUB_ACTOR_WORKER, 3);
    CHECK_EQ_U64(test, EDITORIAL_MODE_API, 1);
    CHECK_EQ_U64(test, EDITORIAL_MODE_MANUAL, 2);
    CHECK_EQ_U64(test, EDITORIAL_MODE_DESK, 3);
    CHECK_EQ_U64(test, EDITORIAL_CLASS_MANUAL, 0);
    CHECK_EQ_U64(test, EDITORIAL_CLASS_LISTING, 1);
    CHECK_EQ_U64(test, EDITORIAL_CLASS_RECORD_ONLY, 2);
    CHECK_EQ_U64(test, EDITORIAL_CLASS_NEITHER, 3);
    CHECK_EQ_U64(test, EDITORIAL_CLASS_DESK, 4);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_NONE, 0);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_PUBLIC_HTTPS, 1);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_PACK, 2);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_PATH, 3);
}

static void t_post_reasons_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_STALE_EVENT_CHANGED, 1);
    CHECK_EQ_U64(test, EDITORIAL_STALE_EVENT_REMOVED, 2);
    CHECK_EQ_U64(test, EDITORIAL_STALE_EVENT_CANCELLED, 3);
    CHECK_EQ_U64(test, EDITORIAL_STALE_RULE_CHANGED, 4);
    CHECK_EQ_U64(test, EDITORIAL_STALE_CHANNEL_DISABLED, 5);
    CHECK_EQ_U64(test, EDITORIAL_STALE_PERSON_EDITS, 6);
    CHECK_EQ_U64(test, EDITORIAL_STALE_EVENT_WITHHELD, 7);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECT_DECLINED, 1);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECT_QUIET_DAY, 2);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECT_RESTRICTED_TERM, 3);
    CHECK_EQ_U64(test, EDITORIAL_POST_REJECT_CADENCE_LIMIT, 4);
    CHECK_EQ_U64(test, EDITORIAL_WITHDRAW_PERSON, 1);
    CHECK_EQ_U64(test, EDITORIAL_WITHDRAW_EVENT_REMOVED, 2);
    CHECK_EQ_U64(test, EDITORIAL_WITHDRAW_EVENT_CANCELLED, 3);
    CHECK_EQ_U64(test, EDITORIAL_WITHDRAW_SUPERSEDED, 4);
}

static void t_pub_and_rejected_reasons_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_UNKNOWN_RESTART, 1);
    CHECK_EQ_U64(test, EDITORIAL_UNKNOWN_LOST, 2);
    CHECK_EQ_U64(test, EDITORIAL_UNKNOWN_TIMEOUT, 3);
    CHECK_EQ_U64(test, EDITORIAL_UNKNOWN_BAD_ANSWER, 4);
    CHECK_EQ_U64(test, EDITORIAL_UNKNOWN_LEASE_EXPIRED, 5);
    CHECK_EQ_U64(test, EDITORIAL_WAIT_MANUAL, 1);
    CHECK_EQ_U64(test, EDITORIAL_WAIT_UNKNOWN, 2);
    CHECK_EQ_U64(test, EDITORIAL_WAIT_CHALLENGE, 3);
    CHECK_EQ_U64(test, EDITORIAL_WAIT_AUTH_FAILED, 4);
    CHECK_EQ_U64(test, EDITORIAL_WAIT_DESK_CONTENT, 5);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_FULL, 1);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_BAD_CHANNEL, 2);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_TOO_LONG, 3);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_TOO_MANY_IMAGES, 4);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_CUT_FIELD, 5);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_BAD_TRANSITION, 6);
    CHECK_EQ_U64(test, EDITORIAL_REJECTED_BAD_RULE, 7);
}

static void t_flags_and_media_bits_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_REQUIRE_NAMED, 1);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_EXTRA_BRANDS, 2);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_AUTO_SCHEDULE, 4);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_FLAGS_ALL, 7);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_CAN_EDIT, 1);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_CAN_DELETE, 2);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_CAN_SCHEDULE, 4);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_TWO_STEP, 8);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_NEEDS_TIMES, 16);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_HAS_ALBUM, 32);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_TEXT_UNLIMITED, 64);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_IMAGE_UNLIMITED, 128);
    CHECK_EQ_U64(test, EDITORIAL_CHAN_FLAGS_ALL, 255);
    CHECK_EQ_U64(test, EDITORIAL_MEDIA_JPEG, 1);
    CHECK_EQ_U64(test, EDITORIAL_MEDIA_PNG, 2);
    CHECK_EQ_U64(test, EDITORIAL_MEDIA_WEBP, 4);
    CHECK_EQ_U64(test, EDITORIAL_MEDIA_ANY, 8);
    CHECK_EQ_U64(test, EDITORIAL_MEDIA_ALL, 15);
}

static void t_limits_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_ID_BYTES, 16);
    CHECK_EQ_U64(test, EDITORIAL_HASH_BYTES, 32);
    CHECK_EQ_U64(test, EDITORIAL_IMAGES_MAX, 4);
    CHECK_EQ_U64(test, EDITORIAL_IMAGE_NAME_BYTES, 32);
    CHECK_EQ_U64(test, EDITORIAL_IMAGES_BYTES, 128);
    CHECK_EQ_U64(test, EDITORIAL_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, EDITORIAL_BRANDS_MAX, 8);
    CHECK_EQ_U64(test, EDITORIAL_KIND_MAX, 3);
    CHECK_EQ_U64(test, EDITORIAL_KIND_MASK_MAX, 15);
    CHECK_EQ_U64(test, EDITORIAL_ROUTES_MAX, 64);
    CHECK_EQ_U64(test, EDITORIAL_LANGS_MAX, 4);
    CHECK_EQ_U64(test, EDITORIAL_SERVICES_MAX, 8);
    CHECK_EQ_U64(test, EDITORIAL_ATTEMPTS_MAX, 100);
    CHECK_EQ_U64(test, EDITORIAL_HTTP_STATUS_MAX, 599);
    CHECK_EQ_U64(test, EDITORIAL_OUTCOME_MAX, 10);
    CHECK_EQ_U64(test, EDITORIAL_CHECKS_MAX, 16);
    CHECK_EQ_U64(test, EDITORIAL_TEXT_MAX, 8192);
    CHECK_EQ_U64(test, EDITORIAL_NOTE_MAX, 512);
    CHECK_EQ_U64(test, EDITORIAL_REMOTE_ID_MAX, 128);
    CHECK_EQ_U64(test, EDITORIAL_URL_MAX, 512);
    CHECK_EQ_U64(test, EDITORIAL_LIVE_TAIL_MAX, 640);
    CHECK_EQ_U64(test, EDITORIAL_ERROR_MAX, 512);
    CHECK_EQ_U64(test, EDITORIAL_CHANNEL_NAME_MAX, 32);
}

static void t_posting_tools_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_TOOL_WAITING, 0);
    CHECK_EQ_U64(test, POSTING_TOOL_SHOW, 1);
    CHECK_EQ_U64(test, POSTING_TOOL_EDIT, 2);
    CHECK_EQ_U64(test, POSTING_TOOL_APPROVE, 3);
    CHECK_EQ_U64(test, POSTING_TOOL_APPROVE_PERIOD, 4);
    CHECK_EQ_U64(test, POSTING_TOOL_REJECT, 5);
    CHECK_EQ_U64(test, POSTING_TOOL_WITHDRAW, 6);
    CHECK_EQ_U64(test, POSTING_TOOL_SCHEDULE, 7);
    CHECK_EQ_U64(test, POSTING_TOOL_WHERE, 8);
    CHECK_EQ_U64(test, POSTING_TOOL_ALERTS, 19);
    CHECK_EQ_U64(test, POSTING_TOOL_WAITING_ALL, 20);
    CHECK_EQ_U64(test, POSTING_TOOL_CLEAR, 21);
    CHECK_EQ_U64(test, POSTING_TOOL_UNKNOWN, 22);
    CHECK_EQ_U64(test, POSTING_TOOL_RESOLVE, 23);
    CHECK_EQ_U64(test, POSTING_TOOL_LAST, 23);
}

static bool fixed_valid(const ev_entry *entry, const void *value, size_t bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, value, bytes);
    return evcat_values(entry, payload, entry->fixed_bytes) == EVCAT_VALID;
}

static void t_post_drafted_bounds_enforced(ctest_t *test) {
    editorial_post_drafted draft = {
        .revision = 1, .text_bytes = 8192, .channel = 16, .brand = 8,
        .kind = 3, .image_count = 4, .origin = 2};
    memset(payload, 'a', sizeof payload);
    memcpy(payload, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_drafted_entry, payload, 224 + 8192), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&editorial_post_drafted_entry, payload, 224 + 8193), EVCAT_LONG);
    draft.revision = 0;
    memcpy(payload, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_drafted_entry, payload, 224 + 8192), EVCAT_OUT_OF_RANGE);
    draft.revision = 1;
    draft.image_count = 5;
    memcpy(payload, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_drafted_entry, payload, 224 + 8192), EVCAT_OUT_OF_RANGE);
    draft.image_count = 4;
    draft.origin = 3;
    memcpy(payload, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_drafted_entry, payload, 224 + 8192), EVCAT_OUT_OF_RANGE);
}

static void t_pub_and_rejected_bounds_enforced(ctest_t *test) {
    editorial_pub_in_flight flight = {.attempt = 100, .channel = 16, .actor = 2};
    editorial_pub_unknown unknown = {.http_status = 599, .channel = 16, .reason = 5, .checks_done = 16};
    editorial_rejected rejected = {.reason = 7};
    CHECK(test, fixed_valid(&editorial_pub_in_flight_entry, &flight, sizeof flight));
    flight.actor = 3;
    CHECK(test, !fixed_valid(&editorial_pub_in_flight_entry, &flight, sizeof flight));
    CHECK(test, fixed_valid(&editorial_pub_unknown_entry, &unknown, sizeof unknown));
    unknown.http_status = 600;
    CHECK(test, !fixed_valid(&editorial_pub_unknown_entry, &unknown, sizeof unknown));
    unknown.http_status = 599;
    unknown.checks_done = 17;
    CHECK(test, !fixed_valid(&editorial_pub_unknown_entry, &unknown, sizeof unknown));
    CHECK(test, fixed_valid(&editorial_rejected_entry, &rejected, sizeof rejected));
    rejected.reason = 0;
    CHECK(test, !fixed_valid(&editorial_rejected_entry, &rejected, sizeof rejected));
    rejected.reason = 8;
    CHECK(test, !fixed_valid(&editorial_rejected_entry, &rejected, sizeof rejected));
}

static void t_channel_and_route_bounds_enforced(ctest_t *test) {
    editorial_channel_desc desc = {
        .flags = 255, .media_formats = 15, .channel = 16, .mode = 3, .outcome_class = 4,
        .service = 8, .enabled = 1, .image_rule = 3, .image_min = 16, .image_max = 16,
        .lang_count = 4, .name_bytes = 32};
    editorial_route_set route = {
        .route_id = 64, .channel = 16, .brand = 8, .kind_mask = 15, .enabled = 1, .flags = 7};
    memset(payload, 'c', sizeof payload);
    memcpy(payload, &desc, sizeof desc);
    CHECK_EQ_I64(test, evcat_values(&editorial_channel_desc_entry, payload, 72 + 32), EVCAT_VALID);
    desc.outcome_class = 5;
    memcpy(payload, &desc, sizeof desc);
    CHECK_EQ_I64(test, evcat_values(&editorial_channel_desc_entry, payload, 72 + 32), EVCAT_OUT_OF_RANGE);
    CHECK(test, fixed_valid(&editorial_route_set_entry, &route, sizeof route));
    route.flags = 8;
    CHECK(test, !fixed_valid(&editorial_route_set_entry, &route, sizeof route));
    route.flags = 7;
    route.route_id = 65;
    CHECK(test, !fixed_valid(&editorial_route_set_entry, &route, sizeof route));
}

static void t_rule_bounds_enforced(ctest_t *test) {
    editorial_rule_zone_set zone = {.std_offset_s = -64800, .dst_offset_s = 64800, .dst_start_month = 12,
                                    .dst_start_hour_utc = 23, .dst_end_month = 12, .dst_end_hour_utc = 23};
    editorial_rule_cadence_set cadence = {.channel = 16, .pref_hour = 23, .pref_minute = 59,
                                          .quiet_weekdays = 127, .forbid_prices = 1, .order_rank = 16};
    editorial_rule_quiet_date quiet_date = {.local_day = 84005};
    CHECK(test, fixed_valid(&editorial_rule_zone_set_entry, &zone, sizeof zone));
    zone.dst_offset_s = 64801;
    CHECK(test, !fixed_valid(&editorial_rule_zone_set_entry, &zone, sizeof zone));
    CHECK(test, fixed_valid(&editorial_rule_cadence_set_entry, &cadence, sizeof cadence));
    cadence.quiet_weekdays = 128;
    CHECK(test, !fixed_valid(&editorial_rule_cadence_set_entry, &cadence, sizeof cadence));
    CHECK(test, fixed_valid(&editorial_rule_quiet_date_set_entry, &quiet_date, sizeof quiet_date));
    quiet_date.local_day = 84006;
    CHECK(test, !fixed_valid(&editorial_rule_quiet_date_set_entry, &quiet_date, sizeof quiet_date));
}

static void t_week_batch_bounds_enforced(ctest_t *test) {
    editorial_rule_week_batch rule = {.channel = 16, .enabled = 1};
    editorial_week_batch_released released = {.week_day = 84005, .total = 2048, .left_out = 1, .channel = 16};
    CHECK(test, fixed_valid(&editorial_rule_week_batch_set_entry, &rule, sizeof rule));
    rule.channel = 0;
    CHECK(test, !fixed_valid(&editorial_rule_week_batch_set_entry, &rule, sizeof rule));
    rule.channel = 16;
    rule.enabled = 2;
    CHECK(test, !fixed_valid(&editorial_rule_week_batch_set_entry, &rule, sizeof rule));
    rule.enabled = 1;
    rule.reserved[0] = 1;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &rule, sizeof rule);
    CHECK_EQ_I64(test, evcat_layout(&editorial_rule_week_batch_set_entry, payload, sizeof rule), EVCAT_NOT_ZERO);
    CHECK(test, fixed_valid(&editorial_week_batch_released_entry, &released, sizeof released));
    released.week_day = 84006;
    CHECK(test, !fixed_valid(&editorial_week_batch_released_entry, &released, sizeof released));
    released.week_day = 0;
    released.total = 0;
    CHECK(test, !fixed_valid(&editorial_week_batch_released_entry, &released, sizeof released));
    released.total = 4;
    released.left_out = 2049;
    CHECK(test, !fixed_valid(&editorial_week_batch_released_entry, &released, sizeof released));
    released.left_out = 0;
    released.channel = 17;
    CHECK(test, !fixed_valid(&editorial_week_batch_released_entry, &released, sizeof released));
}

static void t_term_and_missed_bounds_enforced(ctest_t *test) {
    editorial_rule_term term = {.term_bytes = 64};
    editorial_post_missed missed = {.revision = 1, .channel = 16};
    editorial_missed_limit_set limit = {.limit_s = 604800};
    memset(payload, 't', sizeof payload);
    memcpy(payload, &term, sizeof term);
    CHECK_EQ_I64(test, evcat_values(&editorial_rule_term_added_entry, payload, 8 + 64), EVCAT_VALID);
    term.term_bytes = 0;
    memcpy(payload, &term, sizeof term);
    CHECK_EQ_I64(test, evcat_values(&editorial_rule_term_added_entry, payload, 8), EVCAT_OUT_OF_RANGE);
    CHECK(test, fixed_valid(&editorial_post_missed_entry, &missed, sizeof missed));
    missed.revision = 0;
    CHECK(test, !fixed_valid(&editorial_post_missed_entry, &missed, sizeof missed));
    CHECK(test, fixed_valid(&editorial_missed_limit_set_entry, &limit, sizeof limit));
    limit.limit_s = 59;
    CHECK(test, !fixed_valid(&editorial_missed_limit_set_entry, &limit, sizeof limit));
}

static void t_request_entries_accept_out_of_range_business_fields(ctest_t *test) {
    editorial_draft_wanted draft = {.channel = 99, .image_count = 9, .origin = 5, .actor = 3};
    editorial_approve_wanted approve = {.person = 0, .cut_mask = 7, .actor = 3};
    editorial_pub_due_wanted due = {.attempt = 200, .channel = 99, .mode = 9, .actor = 3};
    CHECK(test, fixed_valid(&editorial_draft_wanted_entry, &draft, sizeof draft));
    CHECK(test, fixed_valid(&editorial_approve_wanted_entry, &approve, sizeof approve));
    CHECK(test, fixed_valid(&editorial_pub_due_wanted_entry, &due, sizeof due));
    draft.actor_pad[0] = 1;
    memcpy(payload, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_layout(&editorial_draft_wanted_entry, payload, sizeof draft), EVCAT_NOT_ZERO);
    approve.reserved[0] = 1;
    memcpy(payload, &approve, sizeof approve);
    CHECK_EQ_I64(test, evcat_layout(&editorial_approve_wanted_entry, payload, sizeof approve), EVCAT_NOT_ZERO);
    due.reserved[0] = 1;
    memcpy(payload, &due, sizeof due);
    CHECK_EQ_I64(test, evcat_layout(&editorial_pub_due_wanted_entry, payload, sizeof due), EVCAT_NOT_ZERO);
}

static void t_drafting_entry_bounds_enforced(ctest_t *test) {
    editorial_planning_window_set window = {.days_before = 1};
    editorial_pub_attention attention = {.revision = 1, .channel = 16, .reason = 4};
    CHECK_EQ_U64(test, EDITORIAL_PLANNING_WINDOW_MIN_DAYS, 1);
    CHECK_EQ_U64(test, EDITORIAL_PLANNING_WINDOW_DEFAULT_DAYS, 30);
    CHECK_EQ_U64(test, EDITORIAL_PLANNING_WINDOW_MAX_DAYS, 365);
    CHECK_EQ_U64(test, EDITORIAL_ATTENTION_EVENT_CHANGED, 1);
    CHECK_EQ_U64(test, EDITORIAL_ATTENTION_EVENT_REMOVED, 2);
    CHECK_EQ_U64(test, EDITORIAL_ATTENTION_EVENT_CANCELLED, 3);
    CHECK_EQ_U64(test, EDITORIAL_ATTENTION_EVENT_HIDDEN, 4);
    CHECK(test, fixed_valid(&editorial_planning_window_set_entry, &window, sizeof window));
    window.days_before = 365;
    CHECK(test, fixed_valid(&editorial_planning_window_set_entry, &window, sizeof window));
    window.days_before = 0;
    CHECK(test, !fixed_valid(&editorial_planning_window_set_entry, &window, sizeof window));
    window.days_before = 366;
    CHECK(test, !fixed_valid(&editorial_planning_window_set_entry, &window, sizeof window));
    CHECK(test, fixed_valid(&editorial_pub_attention_needed_entry, &attention, sizeof attention));
    attention.reason = 0;
    CHECK(test, !fixed_valid(&editorial_pub_attention_needed_entry, &attention, sizeof attention));
    attention.reason = 5;
    CHECK_EQ_I64(test, evcat_values(&editorial_pub_attention_needed_entry, payload, sizeof attention), EVCAT_OUT_OF_RANGE);
}

static void t_handoff_entry_bounds_enforced(ctest_t *test) {
    editorial_route_ids_set ids = {.route_id = 64, .channel = 16, .id_count = 1,
                                   .kinds = {1, 0, 0, 0}, .len_0 = 4};
    editorial_image_base_set base = {.base_bytes = 8};
    memset(payload, 'x', sizeof payload);
    memcpy(payload, &ids, sizeof ids);
    CHECK_EQ_I64(test, evcat_values(&editorial_route_ids_set_entry, payload, 16 + 4), EVCAT_VALID);
    ids.id_count = 5;
    memcpy(payload, &ids, sizeof ids);
    CHECK_EQ_I64(test, evcat_values(&editorial_route_ids_set_entry, payload, 16 + 4), EVCAT_OUT_OF_RANGE);
    ids.id_count = 1;
    ids.kinds[0] = 9;
    memcpy(payload, &ids, sizeof ids);
    CHECK_EQ_I64(test, evcat_values(&editorial_route_ids_set_entry, payload, 16 + 4), EVCAT_OUT_OF_RANGE);
    memcpy(payload, &base, sizeof base);
    CHECK_EQ_I64(test, evcat_values(&editorial_image_base_set_entry, payload, 8 + 8), EVCAT_VALID);
    base.base_bytes = 257;
    memcpy(payload, &base, sizeof base);
    CHECK_EQ_I64(test, evcat_layout(&editorial_image_base_set_entry, payload, 8 + 257), EVCAT_LONG);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_CHAT, 1);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_PAGE, 2);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_ACCOUNT, 3);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_LOCATION, 4);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_MEMBER, 5);
    CHECK_EQ_U64(test, EDITORIAL_ROUTE_ID_USER, 7);
}

static void t_wait_reason_bounds_enforced(ctest_t *test) {
    editorial_pub_waits_person wait = {.channel = 16, .reason = 5};
    CHECK(test, fixed_valid(&editorial_pub_waits_person_entry, &wait, sizeof wait));
    wait.reason = 6;
    CHECK(test, !fixed_valid(&editorial_pub_waits_person_entry, &wait, sizeof wait));
}

CTEST_SUITE("editorial_values",
            {"states_hold_stated_values", t_states_hold_stated_values},
            {"actors_modes_classes_and_image_rules", t_actors_modes_classes_and_image_rules},
            {"post_reasons_hold_stated_values", t_post_reasons_hold_stated_values},
            {"pub_and_rejected_reasons_hold_stated_values",
             t_pub_and_rejected_reasons_hold_stated_values},
            {"flags_and_media_bits_hold_stated_values", t_flags_and_media_bits_hold_stated_values},
            {"limits_hold_stated_values", t_limits_hold_stated_values},
            {"post_drafted_bounds_enforced", t_post_drafted_bounds_enforced},
            {"pub_and_rejected_bounds_enforced", t_pub_and_rejected_bounds_enforced},
            {"wait_reason_bounds_enforced", t_wait_reason_bounds_enforced},
            {"channel_and_route_bounds_enforced", t_channel_and_route_bounds_enforced},
            {"rule_bounds_enforced", t_rule_bounds_enforced},
            {"term_and_missed_bounds_enforced", t_term_and_missed_bounds_enforced},
            {"week_batch_bounds_enforced", t_week_batch_bounds_enforced},
            {"request_entries_accept_out_of_range_business_fields",
             t_request_entries_accept_out_of_range_business_fields},
            {"drafting_entry_bounds_enforced", t_drafting_entry_bounds_enforced},
            {"handoff_entry_bounds_enforced", t_handoff_entry_bounds_enforced},
            {"posting_tools_hold_stated_values", t_posting_tools_hold_stated_values})

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

static void t_post_drafted_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_drafted), 224);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, event_id), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, event_start_utc), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, revision), 40);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, editor), 44);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, text_bytes), 48);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, channel), 50);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, brand), 51);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, kind), 52);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, image_count), 53);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, lang), 54);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, origin), 56);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, reserved), 57);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, source_hash), 64);
    CHECK_EQ_U64(test, offsetof(editorial_post_drafted, images), 96);
    CHECK_EQ_U64(test, editorial_post_drafted_entry.fixed_bytes, 224);
    CHECK_EQ_I64(test, editorial_post_drafted_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_post_drafted_entry.tail_max_bytes, 8192);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_drafted_entry), 8448);
}

static void t_post_stale_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_stale), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_stale, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_stale, cause_event_seq), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_stale, revision), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_stale, reason), 28);
    CHECK_EQ_U64(test, offsetof(editorial_post_stale, reserved), 29);
    CHECK_EQ_U64(test, editorial_post_stale_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_post_stale_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_stale_entry), 64);
}

static void t_post_approved_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_approved), 56);
    CHECK_EQ_U64(test, offsetof(editorial_post_approved, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_approved, revision), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_approved, person), 20);
    CHECK_EQ_U64(test, offsetof(editorial_post_approved, content_hash), 24);
    CHECK_EQ_U64(test, editorial_post_approved_entry.fixed_bytes, 56);
    CHECK_EQ_I64(test, editorial_post_approved_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_approved_entry), 88);
}

static void t_post_scheduled_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_scheduled), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_scheduled, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_scheduled, due_utc), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_scheduled, revision), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_scheduled, channel), 28);
    CHECK_EQ_U64(test, offsetof(editorial_post_scheduled, reserved), 29);
    CHECK_EQ_U64(test, editorial_post_scheduled_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_post_scheduled_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_scheduled_entry), 64);
}

static void t_post_rejected_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_rejected), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, revision), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, person), 20);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, note_bytes), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, reason), 26);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, actor), 27);
    CHECK_EQ_U64(test, offsetof(editorial_post_rejected, reserved), 28);
    CHECK_EQ_U64(test, editorial_post_rejected_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_post_rejected_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_post_rejected_entry.tail_max_bytes, 512);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_rejected_entry), 576);
}

static void t_post_withdrawn_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_withdrawn), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, revision), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, person), 20);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, note_bytes), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, reason), 26);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, actor), 27);
    CHECK_EQ_U64(test, offsetof(editorial_post_withdrawn, reserved), 28);
    CHECK_EQ_U64(test, editorial_post_withdrawn_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_post_withdrawn_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_post_withdrawn_entry.tail_max_bytes, 512);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_withdrawn_entry), 576);
}

static void t_pub_due_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_due), 48);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, post_id), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, due_utc), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, revision), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, attempt), 44);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, channel), 46);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due, mode), 47);
    CHECK_EQ_U64(test, editorial_pub_due_entry.fixed_bytes, 48);
    CHECK_EQ_I64(test, editorial_pub_due_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_due_entry), 80);
}

static void t_pub_in_flight_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_in_flight), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, call_seq), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, deadline_utc), 24);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, call), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, attempt), 36);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, channel), 38);
    CHECK_EQ_U64(test, offsetof(editorial_pub_in_flight, actor), 39);
    CHECK_EQ_U64(test, editorial_pub_in_flight_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, editorial_pub_in_flight_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_in_flight_entry), 72);
}

static void t_pub_live_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_live), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, live_utc), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, person), 24);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, remote_id_bytes), 28);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, url_bytes), 30);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, channel), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, actor), 33);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, confirmed), 34);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live, reserved), 35);
    CHECK_EQ_U64(test, editorial_pub_live_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, editorial_pub_live_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_pub_live_entry.tail_max_bytes, 640);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_live_entry), 712);
}

static void t_pub_failed_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_failed), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, person), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, http_status), 20);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, error_bytes), 22);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, channel), 24);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, outcome), 25);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, actor), 26);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, retryable), 27);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed, reserved), 28);
    CHECK_EQ_U64(test, editorial_pub_failed_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_pub_failed_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_pub_failed_entry.tail_max_bytes, 512);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_failed_entry), 576);
}

static void t_pub_unknown_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_unknown), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, call_seq), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, next_check_utc), 24);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, http_status), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, channel), 34);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, reason), 35);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, checks_done), 36);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown, reserved), 37);
    CHECK_EQ_U64(test, editorial_pub_unknown_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, editorial_pub_unknown_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_unknown_entry), 72);
}

static void t_pub_waits_person_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_waits_person), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, call_seq), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, note_bytes), 24);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, channel), 26);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, reason), 27);
    CHECK_EQ_U64(test, offsetof(editorial_pub_waits_person, reserved), 28);
    CHECK_EQ_U64(test, editorial_pub_waits_person_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, editorial_pub_waits_person_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_pub_waits_person_entry.tail_max_bytes, 512);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_waits_person_entry), 576);
}

static void t_channel_set_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_channel_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, channel), 0);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, mode), 1);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, enabled), 2);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, lang_count), 3);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, name_bytes), 4);
    CHECK_EQ_U64(test, offsetof(editorial_channel_set, reserved), 5);
    CHECK_EQ_U64(test, editorial_channel_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, editorial_channel_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_channel_set_entry.tail_max_bytes, 32);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_channel_set_entry), 72);
}

static void t_route_set_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_route_set), 16);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, lead_s), 0);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, route_id), 4);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, channel), 6);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, brand), 7);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, kind_mask), 8);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, enabled), 9);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, lang), 10);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, flags), 12);
    CHECK_EQ_U64(test, offsetof(editorial_route_set, reserved), 13);
    CHECK_EQ_U64(test, editorial_route_set_entry.fixed_bytes, 16);
    CHECK_EQ_I64(test, editorial_route_set_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_route_set_entry), 48);
}

static void t_channel_desc_sizes_and_head(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_channel_desc), 72);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, text_max_chars), 0);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, caption_max_chars), 4);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_max_bytes), 8);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, sched_min_s), 12);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, sched_max_s), 16);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, rate_per_day), 20);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, rate_per_hour), 24);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, min_gap_s), 28);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, flags), 32);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, media_formats), 34);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, title_max_chars), 36);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, hashtag_max), 38);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_min_width), 40);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_min_height), 42);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, aspect_min_x1000), 44);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, aspect_max_x1000), 46);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, aspect_pref_x1000), 48);
    CHECK_EQ_U64(test, editorial_channel_desc_entry.fixed_bytes, 72);
    CHECK_EQ_I64(test, editorial_channel_desc_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_channel_desc_entry.tail_max_bytes, 32);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_channel_desc_entry), 136);
}

static void t_channel_desc_tail_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, channel), 50);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, mode), 51);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, outcome_class), 52);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, service), 53);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, enabled), 54);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_rule), 55);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_min), 56);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, image_max), 57);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, lang_count), 58);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, name_bytes), 59);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, langs), 60);
    CHECK_EQ_U64(test, offsetof(editorial_channel_desc, reserved), 68);
}

static void t_rejected_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_rejected), 24);
    CHECK_EQ_U64(test, offsetof(editorial_rejected, subject), 0);
    CHECK_EQ_U64(test, offsetof(editorial_rejected, reason), 16);
    CHECK_EQ_U64(test, offsetof(editorial_rejected, reserved), 17);
    CHECK_EQ_U64(test, editorial_rejected_entry.fixed_bytes, 24);
    CHECK_EQ_I64(test, editorial_rejected_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rejected_entry), 56);
}

static void t_draft_wanted_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_draft_wanted), 232);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, post_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, event_id), 16);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, event_start_utc), 32);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, revision), 40);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, editor), 44);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, text_bytes), 48);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, channel), 50);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, brand), 51);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, kind), 52);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, image_count), 53);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, lang), 54);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, origin), 56);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, reserved), 57);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, source_hash), 64);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, images), 96);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, actor), 224);
    CHECK_EQ_U64(test, offsetof(editorial_draft_wanted, actor_pad), 225);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_draft_wanted_entry), 8456);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_edit_wanted_entry), 8456);
}

static void t_post_request_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_approve_wanted), 64);
    CHECK_EQ_U64(test, offsetof(editorial_approve_wanted, cut_mask), 56);
    CHECK_EQ_U64(test, offsetof(editorial_approve_wanted, actor), 58);
    CHECK_EQ_U64(test, offsetof(editorial_approve_wanted, reserved), 59);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_approve_wanted_entry), 96);
    CHECK_EQ_U64(test, sizeof(editorial_note_wanted), 32);
    CHECK_EQ_U64(test, offsetof(editorial_note_wanted, note_bytes), 24);
    CHECK_EQ_U64(test, offsetof(editorial_note_wanted, actor), 27);
    CHECK_EQ_U64(test, offsetof(editorial_note_wanted, sender), 28);
    CHECK_EQ_U64(test, offsetof(editorial_note_wanted, reserved), 29);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_reject_wanted_entry), 576);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_withdraw_wanted_entry), 576);
    CHECK_EQ_U64(test, sizeof(editorial_stale_wanted), 32);
    CHECK_EQ_U64(test, offsetof(editorial_stale_wanted, actor), 29);
    CHECK_EQ_U64(test, offsetof(editorial_stale_wanted, reserved), 30);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_stale_wanted_entry), 64);
    CHECK_EQ_U64(test, sizeof(editorial_schedule_wanted), 32);
    CHECK_EQ_U64(test, offsetof(editorial_schedule_wanted, channel), 28);
    CHECK_EQ_U64(test, offsetof(editorial_schedule_wanted, actor), 29);
    CHECK_EQ_U64(test, offsetof(editorial_schedule_wanted, reserved), 30);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_schedule_wanted_entry), 64);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_schedule_checked_entry), 64);
}

static void t_pub_request_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_due_wanted), 56);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due_wanted, actor), 48);
    CHECK_EQ_U64(test, offsetof(editorial_pub_due_wanted, reserved), 49);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_due_wanted_entry), 88);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_due_checked_entry), 88);
    CHECK_EQ_U64(test, sizeof(editorial_pub_flight_report), 48);
    CHECK_EQ_U64(test, offsetof(editorial_pub_flight_report, sender), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_flight_report, reserved), 41);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_flight_report_entry), 80);
    CHECK_EQ_U64(test, sizeof(editorial_pub_live_report), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live_report, sender), 35);
    CHECK_EQ_U64(test, offsetof(editorial_pub_live_report, reserved), 36);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_live_report_entry), 712);
    CHECK_EQ_U64(test, sizeof(editorial_pub_failed_report), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed_report, sender), 28);
    CHECK_EQ_U64(test, offsetof(editorial_pub_failed_report, reserved), 29);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_failed_report_entry), 576);
    CHECK_EQ_U64(test, sizeof(editorial_pub_unknown_report), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown_report, sender), 37);
    CHECK_EQ_U64(test, offsetof(editorial_pub_unknown_report, reserved), 38);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_unknown_report_entry), 72);
    CHECK_EQ_U64(test, sizeof(editorial_pub_wait_report), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_wait_report, sender), 28);
    CHECK_EQ_U64(test, offsetof(editorial_pub_wait_report, reserved), 29);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_wait_report_entry), 576);
}

static void t_rule_and_schedule_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_rule_zone_set), 16);
    CHECK_EQ_U64(test, offsetof(editorial_rule_zone_set, dst_start_month), 8);
    CHECK_EQ_U64(test, offsetof(editorial_rule_zone_set, reserved), 12);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_zone_set_entry), 48);
    CHECK_EQ_U64(test, sizeof(editorial_rule_cadence_set), 16);
    CHECK_EQ_U64(test, offsetof(editorial_rule_cadence_set, channel), 10);
    CHECK_EQ_U64(test, offsetof(editorial_rule_cadence_set, order_rank), 15);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_cadence_set_entry), 48);
    CHECK_EQ_U64(test, sizeof(editorial_rule_quiet_date), 4);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_quiet_date_set_entry), 36);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_quiet_date_removed_entry), 36);
    CHECK_EQ_U64(test, sizeof(editorial_rule_term), 8);
    CHECK_EQ_U64(test, offsetof(editorial_rule_term, reserved), 1);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_term_added_entry), 104);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_term_removed_entry), 104);
    CHECK_EQ_U64(test, sizeof(editorial_rule_slot_set), 32);
    CHECK_EQ_U64(test, offsetof(editorial_rule_slot_set, channel), 24);
    CHECK_EQ_U64(test, sizeof(editorial_rule_slot_removed), 24);
    CHECK_EQ_U64(test, offsetof(editorial_rule_slot_removed, channel), 16);
    CHECK_EQ_U64(test, sizeof(editorial_post_missed), 32);
    CHECK_EQ_U64(test, offsetof(editorial_post_missed, due_utc), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_missed, revision), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_missed, channel), 28);
    CHECK_EQ_U64(test, offsetof(editorial_post_missed, reserved), 29);
    CHECK_EQ_U64(test, sizeof(editorial_missed_limit_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_missed_limit_set, reserved), 4);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_missed_limit_set_entry), 40);
}

static void t_drafting_entry_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_planning_window_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_planning_window_set, days_before), 0);
    CHECK_EQ_U64(test, offsetof(editorial_planning_window_set, reserved), 2);
    CHECK_EQ_U64(test, editorial_planning_window_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, editorial_planning_window_set_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_planning_window_set_entry), 40);
    CHECK_EQ_U64(test, sizeof(editorial_pub_attention), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, post_id), 16);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, revision), 32);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, channel), 36);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, reason), 37);
    CHECK_EQ_U64(test, offsetof(editorial_pub_attention, reserved), 38);
    CHECK_EQ_U64(test, editorial_pub_attention_needed_entry.fixed_bytes, 40);
    CHECK_EQ_I64(test, editorial_pub_attention_needed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_pub_attention_needed_entry), 72);
}

static void t_week_batch_entry_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_rule_week_batch), 8);
    CHECK_EQ_U64(test, offsetof(editorial_rule_week_batch, channel), 0);
    CHECK_EQ_U64(test, offsetof(editorial_rule_week_batch, enabled), 1);
    CHECK_EQ_U64(test, offsetof(editorial_rule_week_batch, reserved), 2);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_rule_week_batch_set_entry), 40);
    CHECK_EQ_U64(test, sizeof(editorial_week_batch_released), 12);
    CHECK_EQ_U64(test, offsetof(editorial_week_batch_released, week_day), 0);
    CHECK_EQ_U64(test, offsetof(editorial_week_batch_released, total), 4);
    CHECK_EQ_U64(test, offsetof(editorial_week_batch_released, left_out), 6);
    CHECK_EQ_U64(test, offsetof(editorial_week_batch_released, channel), 8);
    CHECK_EQ_U64(test, offsetof(editorial_week_batch_released, reserved), 9);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_week_batch_released_entry), 44);
}

static void t_handoff_entry_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_route_ids_set), 16);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, route_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, channel), 2);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, id_count), 3);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, kinds), 4);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, len_0), 8);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, len_1), 9);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, len_2), 10);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, len_3), 11);
    CHECK_EQ_U64(test, offsetof(editorial_route_ids_set, reserved), 12);
    CHECK_EQ_U64(test, editorial_route_ids_set_entry.fixed_bytes, 16);
    CHECK_EQ_I64(test, editorial_route_ids_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_route_ids_set_entry.tail_max_bytes, 256);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_route_ids_set_entry), 304);
    CHECK_EQ_U64(test, sizeof(editorial_image_base_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_image_base_set, base_bytes), 0);
    CHECK_EQ_U64(test, offsetof(editorial_image_base_set, reserved), 2);
    CHECK_EQ_U64(test, editorial_image_base_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, editorial_image_base_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_image_base_set_entry.tail_max_bytes, 256);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_image_base_set_entry), 296);
}

static void t_route_story_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_route_story_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_route_story_set, route_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_route_story_set, channel), 2);
    CHECK_EQ_U64(test, offsetof(editorial_route_story_set, story), 3);
    CHECK_EQ_U64(test, offsetof(editorial_route_story_set, reserved), 4);
    CHECK_EQ_U64(test, editorial_route_story_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, editorial_route_story_set_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_route_story_set_entry), 40);
}

static evcat_validity entries_account(uint8_t channel, uint8_t account) {
    editorial_channel_account item = {.channel = channel, .account = account};
    unsigned char payload[sizeof item];
    memcpy(payload, &item, sizeof item);
    return evcat_values(&editorial_channel_account_entry, payload, sizeof payload);
}

static void t_channel_account_layout_and_values(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_channel_account), 8);
    CHECK_EQ_U64(test, offsetof(editorial_channel_account, channel), 0);
    CHECK_EQ_U64(test, offsetof(editorial_channel_account, account), 1);
    CHECK_EQ_U64(test, offsetof(editorial_channel_account, reserved), 2);
    CHECK_EQ_I64(test, editorial_channel_account_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_channel_account_entry), 40);
    CHECK_EQ_I64(test, entries_account(1, EDITORIAL_ACCOUNT_TEST), EVCAT_VALID);
    CHECK_EQ_I64(test, entries_account(16, EDITORIAL_ACCOUNT_LIVE), EVCAT_VALID);
    CHECK(test, entries_account(0, EDITORIAL_ACCOUNT_LIVE) != EVCAT_VALID);
    CHECK(test, entries_account(17, EDITORIAL_ACCOUNT_LIVE) != EVCAT_VALID);
    CHECK(test, entries_account(1, 0) != EVCAT_VALID);
    CHECK(test, entries_account(1, 3) != EVCAT_VALID);
}

CTEST_SUITE("editorial_entries",
            {"post_drafted_layout", t_post_drafted_layout},
            {"post_stale_layout", t_post_stale_layout},
            {"post_approved_layout", t_post_approved_layout},
            {"post_scheduled_layout", t_post_scheduled_layout},
            {"post_rejected_layout", t_post_rejected_layout},
            {"post_withdrawn_layout", t_post_withdrawn_layout},
            {"pub_due_layout", t_pub_due_layout},
            {"pub_in_flight_layout", t_pub_in_flight_layout},
            {"pub_live_layout", t_pub_live_layout},
            {"pub_failed_layout", t_pub_failed_layout},
            {"pub_unknown_layout", t_pub_unknown_layout},
            {"pub_waits_person_layout", t_pub_waits_person_layout},
            {"channel_set_layout", t_channel_set_layout},
            {"route_set_layout", t_route_set_layout},
            {"channel_desc_sizes_and_head", t_channel_desc_sizes_and_head},
            {"channel_desc_tail_offsets", t_channel_desc_tail_offsets},
            {"rejected_layout", t_rejected_layout},
            {"draft_wanted_layout", t_draft_wanted_layout},
            {"post_request_layouts", t_post_request_layouts},
            {"pub_request_layouts", t_pub_request_layouts},
            {"rule_and_schedule_layouts", t_rule_and_schedule_layouts},
            {"drafting_entry_layouts", t_drafting_entry_layouts},
            {"handoff_entry_layouts", t_handoff_entry_layouts},
            {"week_batch_entry_layouts", t_week_batch_entry_layouts},
            {"route_story_layout", t_route_story_layout},
            {"channel_account_layout_and_values", t_channel_account_layout_and_values})

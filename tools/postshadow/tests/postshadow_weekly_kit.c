#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

static _Alignas(16) unsigned char postshadow_weekly_kit_buf[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];

bool postshadow_kit_set_zone(const posting_zone_setting *zone) {
    editorial_rule_zone_set payload;
    if (zone == NULL) return false;
    memset(&payload, 0, sizeof payload);
    payload.std_offset_s = zone->std_offset_s;
    payload.dst_offset_s = zone->dst_offset_s;
    payload.dst_start_month = zone->dst_start_month;
    payload.dst_start_hour_utc = zone->dst_start_hour_utc;
    payload.dst_end_month = zone->dst_end_month;
    payload.dst_end_hour_utc = zone->dst_end_hour_utc;
    return postshadow_kit_step_event(EDITORIAL_RULE_ZONE_SET, &payload, sizeof payload);
}

bool postshadow_kit_open_in_zone(void) {
    const posting_zone_setting zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    return postshadow_kit_open() && postshadow_kit_set_zone(&zone);
}

static void postshadow_weekly_kit_post_id(const postshadow_kit_weekly *spec, uint8_t out_id[EDITORIAL_ID_BYTES]) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = 0x11u;
    out_id[12] = spec->channel;
    out_id[13] = (uint8_t)spec->lang[0];
    out_id[14] = (uint8_t)spec->lang[1];
    out_id[15] = spec->post_id_tag != 0u ? spec->post_id_tag : spec->event_tag;
}

static void postshadow_weekly_kit_images(const postshadow_kit_weekly *spec, editorial_draft_wanted *req) {
    memset(req->images, 0, sizeof req->images);
    req->image_count = spec->image_count;
    for (uint8_t index = 0; index < spec->image_count && index < EDITORIAL_IMAGES_MAX; index++) {
        size_t length = strlen(spec->images[index]);
        if (length > EDITORIAL_IMAGE_NAME_BYTES) length = EDITORIAL_IMAGE_NAME_BYTES;
        memcpy(req->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES, spec->images[index], length);
    }
}

static bool postshadow_weekly_kit_draft(const postshadow_kit_weekly *spec) {
    editorial_draft_wanted req;
    size_t text_len = strlen(spec->text);
    memset(&req, 0, sizeof req);
    postshadow_weekly_kit_post_id(spec, req.post_id);
    req.event_id[15] = spec->event_tag;
    posting_approval_mark_no_event(req.event_id);
    req.event_start_utc = spec->event_start_utc != 0 ? spec->event_start_utc : spec->due_utc;
    req.revision = 1u;
    req.editor = 7u;
    req.text_bytes = (uint16_t)text_len;
    req.channel = spec->channel;
    req.brand = 1u;
    req.lang[0] = spec->lang[0];
    req.lang[1] = spec->lang[1];
    req.origin = EDITORIAL_ORIGIN_PERSON;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    postshadow_weekly_kit_images(spec, &req);
    memcpy(postshadow_weekly_kit_buf, &req, sizeof req);
    if (text_len > 0) memcpy(postshadow_weekly_kit_buf + sizeof req, spec->text, text_len);
    return postshadow_kit_step_event(EDITORIAL_DRAFT_WANTED, postshadow_weekly_kit_buf,
                                     (uint32_t)(sizeof req + text_len));
}

static bool postshadow_weekly_kit_approve(const postshadow_kit_weekly *spec) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    postshadow_weekly_kit_post_id(spec, req.post_id);
    req.revision = 1u;
    req.person = 7u;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    if (!postshadow_kit_route_and_hash(spec->channel, spec->lang, req.post_id, req.content_hash)) return false;
    return postshadow_kit_step_event(EDITORIAL_APPROVE_WANTED, &req, sizeof req);
}

static bool postshadow_weekly_kit_schedule(const postshadow_kit_weekly *spec) {
    editorial_schedule_wanted req;
    memset(&req, 0, sizeof req);
    postshadow_weekly_kit_post_id(spec, req.post_id);
    req.due_utc = spec->due_utc;
    req.revision = 1u;
    req.channel = spec->channel;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    return postshadow_kit_step_event(EDITORIAL_SCHEDULE_WANTED, &req, sizeof req);
}

static bool postshadow_weekly_kit_stale(const postshadow_kit_weekly *spec) {
    editorial_stale_wanted req;
    memset(&req, 0, sizeof req);
    postshadow_weekly_kit_post_id(spec, req.post_id);
    req.cause_event_seq = 1u;
    req.revision = 1u;
    req.reason = EDITORIAL_STALE_EVENT_CHANGED;
    req.actor = EDITORIAL_ORIGIN_SYSTEM;
    return postshadow_kit_step_event(EDITORIAL_STALE_WANTED, &req, sizeof req);
}

bool postshadow_kit_add_weekly_draft(const postshadow_kit_weekly *spec) {
    if (spec == NULL || spec->text == NULL) return false;
    if (!postshadow_weekly_kit_draft(spec)) return false;
    if ((spec->approve || spec->schedule) && !postshadow_weekly_kit_approve(spec)) return false;
    if (spec->schedule && !postshadow_weekly_kit_schedule(spec)) return false;
    return !spec->mark_stale || postshadow_weekly_kit_stale(spec);
}

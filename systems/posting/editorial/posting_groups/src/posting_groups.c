#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"

const posting_group_wait posting_groups_waiting[POSTING_VIEW_GROUPS - 1] = {
    {{"pictures_missing", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_PICTURES, {0}},
    {{"drafts", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_DRAFTS, {0}},
    {{"edited_texts_kept", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_KEPT, {0}},
    {{"stale", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_STALE, {0}},
    {{"held_batches", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_HELD, {0}},
    {{"publications_wait", NULL, POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_WAITS, {0}},
    {{"unknown", "resolve", POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_UNKNOWN, {0}},
    {{"manual_packs", "manual_posted", POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_PACKS, {0}},
    {{"posts_stopped", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_STOPPED, {0}},
    {{"channels_disabled", "channel_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_DISABLED, {0}},
    {{"no_destination", "route_ids_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_NOWHERE, {0}},
    {{"held_back", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_HELD_BACK, {0}},
    {{"quiet_days", "withdraw", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_QUIET, {0}},
    {{"changes_paused", "none", POSTING_ALERT_ARG_NONE, {0}}, POSTING_VIEW_GROUP_PAUSED, {0}},
    {{"no_time", "schedule", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_NO_TIME, {0}},
    {{"posts_missed", "schedule", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_MISSED, {0}},
    {{"plans_lost", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_LOST, {0}},
    {{"posts_failed", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_FAILED, {0}},
    {{"posts_not_sent", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_NOT_SENT, {0}},
    {{"event_begun", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_BEGUN, {0}}
};

uint8_t posting_groups_on_page(uint8_t group, uint8_t post_state) {
    if (group != POSTING_VIEW_GROUP_LOST) return group;
    if (post_state == EDITORIAL_POST_DRAFT) return POSTING_VIEW_GROUP_DRAFTS;
    return post_state == EDITORIAL_POST_APPROVED_STATE ? POSTING_VIEW_GROUP_NO_TIME : group;
}

void posting_groups_note(posting_group *group, int64_t stamp_us, const uint8_t subject[EDITORIAL_ID_BYTES]) {
    group->count += 1u;
    if (group->has != 0) {
        if (stamp_us > group->oldest_us) return;
        if (stamp_us == group->oldest_us && memcmp(subject, group->subject, EDITORIAL_ID_BYTES) >= 0) return;
    }
    group->oldest_us = stamp_us;
    memcpy(group->subject, subject, EDITORIAL_ID_BYTES);
    group->has = 1u;
}

static uint64_t group_age_s(int64_t now_us, const posting_group *group) {
    if (group->count == 0 || now_us == INT64_MIN || group->oldest_us == INT64_MIN) return 0;
    if (now_us < group->oldest_us) return 0;
    return ((uint64_t)now_us - (uint64_t)group->oldest_us) / CORE_MICROS_PER_SECOND;
}

void posting_groups_put_arg(posting_view_buf *buf, uint8_t arg, const posting_group *group) {
    if (arg == POSTING_ALERT_ARG_POST) {
        posting_view_buf_cstr(buf, " post_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_PUB) {
        posting_view_buf_cstr(buf, " pub_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_CHANNEL) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, group->channel);
    } else if (arg == POSTING_ALERT_ARG_JOB) {
        posting_view_buf_cstr(buf, " job_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_SITE) {
        posting_view_buf_cstr(buf, " site_id=");
        posting_view_buf_u64(buf, group->site_id);
        posting_view_buf_cstr(buf, " reason=");
        posting_view_buf_u64(buf, group->reason);
    }
}

static void posting_groups_put_tail(posting_view_buf *buf, const posting_group *group) {
    if (group->others != 0) {
        posting_view_buf_cstr(buf, group->others_label);
        posting_view_buf_u64(buf, group->others);
    }
    if (group->refused != 0) {
        posting_view_buf_cstr(buf, " others_refused=");
        posting_view_buf_u64(buf, group->refused);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_groups_put_line(posting_view_buf *buf, int64_t now_us, const posting_group *group,
                             const posting_group_line *desc) {
    posting_view_buf_cstr(buf, desc->label);
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, group->count);
    posting_view_buf_cstr(buf, " oldest_age_s=");
    posting_view_buf_u64(buf, group_age_s(now_us, group));
    if (group->count == 0) {
        posting_view_buf_cstr(buf, " action=none\n");
        return;
    }
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, desc->action);
    posting_groups_put_arg(buf, desc->arg, group);
    posting_groups_put_tail(buf, group);
}

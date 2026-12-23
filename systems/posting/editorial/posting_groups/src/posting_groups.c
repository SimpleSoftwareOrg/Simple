#include <string.h>

#include "systems/posting/editorial/posting_groups/posting_groups.h"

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
    return ((uint64_t)now_us - (uint64_t)group->oldest_us) / 1000000u;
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
    if (group->others != 0) {
        posting_view_buf_cstr(buf, group->others_label);
        posting_view_buf_u64(buf, group->others);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

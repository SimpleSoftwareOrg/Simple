#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"

enum { WEEK_SUM_CHANGES = WEEK_WATCH_MARKED + WEEK_WATCH_EVENTS };

typedef struct week_sum_event {
    int64_t start_utc;
    int64_t end_utc;
    uint8_t status;
    uint8_t brand;
    uint8_t is_there;
    uint8_t reserved;
    uint32_t name_len;
    char name[WEEK_WATCH_NAME_MAX];
} week_sum_event;

typedef struct week_sum_link {
    uint8_t before_sum[WEEK_WATCH_HASH_BYTES];
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_sum_event was;
    week_sum_event now;
    uint32_t kind;
    uint8_t reserved[4];
} week_sum_link;

const week_watch_mark *week_watch_sheet_mark(const week_watch_post *post) {
    return post->online.set != 0 ? &post->online : &post->written;
}

static void week_sum_put(week_sum_event *out, const week_watch_event *event) {
    memset(out, 0, sizeof *out);
    if (event == NULL) return;
    out->start_utc = event->start_utc;
    out->end_utc = event->end_utc;
    out->status = event->status;
    out->brand = event->brand;
    out->name_len = event->name_len;
    out->is_there = 1u;
    memcpy(out->name, event->name, event->name_len);
}

static const uint8_t *week_sum_id(const week_watch_change *change) {
    return change->before != NULL ? change->before->event_id : change->after->event_id;
}

static void week_sum_sort(week_watch_change *changes, uint32_t count) {
    for (uint32_t index = 1; index < count; index++) {
        const week_watch_change moving = changes[index];
        uint32_t spot = index;
        while (spot > 0 && memcmp(week_sum_id(&changes[spot - 1u]), week_sum_id(&moving), WEEK_WATCH_ID_BYTES) > 0) {
            changes[spot] = changes[spot - 1u];
            spot -= 1u;
        }
        changes[spot] = moving;
    }
}

static bool week_sum_chain(week_sum_link *link, const week_watch_change *change) {
    uint8_t sum[WEEK_WATCH_HASH_BYTES];
    memcpy(link->event_id, week_sum_id(change), WEEK_WATCH_ID_BYTES);
    week_sum_put(&link->was, change->before);
    week_sum_put(&link->now, change->after);
    link->kind = (uint32_t)change->kind;
    if (!sha256_of(link, sizeof *link, sum)) return false;
    memcpy(link->before_sum, sum, sizeof sum);
    return true;
}

static bool week_sum_left_out(uint8_t out[WEEK_WATCH_HASH_BYTES]) {
    static const char words[] = "posting.week.not_watched";
    return sha256_of(words, sizeof words - 1u, out);
}

bool week_watch_sheet_sum(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES], int64_t now_utc,
                          uint8_t out[WEEK_WATCH_HASH_BYTES]) {
    static week_watch_change changes[WEEK_SUM_CHANGES];
    static week_sum_link link;
    const week_watch_post *post = week_watch_find(state, post_id);
    week_watch_since since;
    uint32_t count;
    if (week_watch_is_left_out(state, post_id)) return week_sum_left_out(out);
    if (post == NULL) return false;
    since = (week_watch_since){.post = post, .mark = week_watch_sheet_mark(post), .now_utc = now_utc};
    count = week_watch_changes(state, &since, changes, WEEK_SUM_CHANGES);
    if (count == 0 || count > WEEK_SUM_CHANGES) return false;
    week_sum_sort(changes, count);
    memset(&link, 0, sizeof link);
    for (uint32_t index = 0; index < count; index++) {
        if (!week_sum_chain(&link, &changes[index])) return false;
    }
    memcpy(out, link.before_sum, WEEK_WATCH_HASH_BYTES);
    return true;
}

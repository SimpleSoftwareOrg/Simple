#include <string.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static const posting_book_pub *own_publication(const posting_setup_switch *facts, const posts_entry *entry) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &facts->from->content->pubs[slot];
        if (pub->used == 0 || pub->channel != entry->channel || pub->revision != entry->revision) continue;
        if (memcmp(pub->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0) return pub;
    }
    return NULL;
}

typedef struct posting_setup_switch_due {
    int64_t due_utc;
    channel_side_stay stay;
    uint8_t reserved[4];
} posting_setup_switch_due;

static channel_side_stay stay_of(const posting_book_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_LIVE || pub->state == POSTING_BOOK_PUB_UNKNOWN || pub->sent.has_left != 0) return CHANNEL_SIDE_NOT_DUE;
    if (pub->mode == EDITORIAL_MODE_API) return pub->state == POSTING_BOOK_PUB_WAITS ? CHANNEL_SIDE_NOT_DUE : CHANNEL_SIDE_UNSENT;
    return pub->state == POSTING_BOOK_PUB_FAILED ? CHANNEL_SIDE_UNSENT : CHANNEL_SIDE_PACK;
}

static bool has_begun(const posting_setup_switch *facts, const posts_entry *entry) {
    const int64_t start = posting_phase_start_of(entry->event_id, entry->event_start_utc);
    return posting_phase_of(start, 0, facts->now_us / 1000000) != POSTING_PHASE_AHEAD;
}

static posting_setup_switch_due due_of(const posting_setup_switch *facts, const posts_entry *entry) {
    const schedule_entry *plan = schedule_find(facts->from->schedule, entry->post_id);
    const posting_book_pub *pub = own_publication(facts, entry);
    posting_setup_switch_due due = {0};
    if (entry->channel != facts->channel) return due;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return due;
    if (pub != NULL) return (posting_setup_switch_due){.due_utc = pub->due_utc, .stay = stay_of(pub)};
    if (plan == NULL || !schedule_due_utc(facts->from->schedule, entry->post_id, &due.due_utc) || due.due_utc > facts->now_us / 1000000) return due;
    due.stay = has_begun(facts, entry) ? CHANNEL_SIDE_LATE_BEGUN : CHANNEL_SIDE_LATE;
    return due;
}

uint32_t posting_setup_switch_count_due(const posting_setup_switch *facts) {
    uint32_t due = 0;
    for (uint32_t slot = 0; slot < posting_setup_switch_posts(facts); slot++) {
        const posts_entry *entry = &facts->from->posts->entries[slot];
        const posting_book_pub *pub = own_publication(facts, entry);
        if (pub != NULL && pub->state != POSTING_BOOK_PUB_DUE) continue;
        if (due_of(facts, entry).stay != CHANNEL_SIDE_NOT_DUE) due += 1u;
    }
    return due;
}

static void put_line(posting_view_buf *buf, const posting_setup_switch *facts, const posts_entry *entry, const posting_setup_switch_due *due) {
    posting_setup_switch_put_title(buf, facts, entry);
    posting_view_buf_cstr(buf, ": its time was ");
    posting_setup_switch_put_time(buf, facts->from->rules, due->due_utc);
    channel_side_put_step(buf, due->stay, entry->post_id);
}

void posting_setup_switch_put_staying(posting_view_buf *buf, const posting_setup_switch *facts) {
    uint32_t named = 0;
    uint32_t left_out = 0;
    for (uint32_t slot = 0; slot < posting_setup_switch_posts(facts); slot++) {
        const posts_entry *entry = &facts->from->posts->entries[slot];
        const posting_setup_switch_due due = due_of(facts, entry);
        if (due.stay == CHANNEL_SIDE_NOT_DUE) continue;
        if (buf->cap - buf->used < POSTING_SETUP_SWITCH_ROOM) {
            left_out += 1u;
            continue;
        }
        if (named == 0) posting_view_buf_cstr(buf, "These posts do not go out by themselves, because their time came before:\n");
        put_line(buf, facts, entry, &due);
        named += 1u;
    }
    channel_side_put_more(buf, left_out, "alerts");
}

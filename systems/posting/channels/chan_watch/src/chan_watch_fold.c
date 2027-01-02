#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static bool nonzero_id(const uint8_t identifier[CHANNELS_ID_BYTES]) {
    for (uint32_t index = 0; index < CHANNELS_ID_BYTES; index++) {
        if (identifier[index] != 0) return true;
    }
    return false;
}

static bool valid_config(const channels_watch_config *event) {
    if (event->person == 0) return false;
    if (event->first_delay_s < CHAN_WATCH_MIN_FIRST_DELAY_S || event->first_delay_s > CHAN_WATCH_MAX_FIRST_DELAY_S) {
        return false;
    }
    if (event->repeat_s < CHAN_WATCH_MIN_REPEAT_S || event->repeat_s > CHAN_WATCH_MAX_REPEAT_S) return false;
    return event->watch_days >= CHAN_WATCH_MIN_DAYS && event->watch_days <= CHAN_WATCH_MAX_DAYS;
}

void chan_watch_book_on_watch_config(chan_watch_book *book, const ev_head *head, const channels_watch_config *event) {
    (void)head;
    if (!valid_config(event)) return;
    book->policy.first_delay_s = event->first_delay_s;
    book->policy.repeat_s = event->repeat_s;
    book->policy.watch_days = event->watch_days;
    book->policy.reserved = 0;
    book->policy_set = 1;
}

static void save_link_until(chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t until_utc) {
    uint32_t index = chan_watch_find_link(book, pub_id);
    if (index == CHAN_WATCH_LINK_CAP) {
        index = chan_watch_alloc_link_slot(book);
        if (index == CHAN_WATCH_LINK_CAP) return;
        memset(&book->links[index], 0, sizeof book->links[index]);
        memcpy(book->links[index].pub_id, pub_id, CHANNELS_ID_BYTES);
        book->links[index].used = 1;
    }
    book->links[index].until_utc = until_utc;
    book->links[index].has_until = 1;
}

void chan_watch_book_on_watch_until_set(chan_watch_book *book, const ev_head *head,
                                   const channels_watch_until_set *event) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel) || event->until_utc <= 0) return;
    save_link_until(book, event->pub_id, event->until_utc);
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    book->items[index].until_utc = event->until_utc;
    book->items[index].has_until = 1;
}

static void apply_link_to_item(const chan_watch_book *book, chan_watch_item *item) {
    uint32_t link_idx = chan_watch_find_link(book, item->pub_id);
    if (link_idx == CHAN_WATCH_LINK_CAP) return;
    memcpy(item->post_id, book->links[link_idx].post_id, CHANNELS_ID_BYTES);
    item->revision = book->links[link_idx].revision;
    if (book->links[link_idx].has_until != 0) {
        item->until_utc = book->links[link_idx].until_utc;
        item->has_until = 1;
    }
}

static void fill_watched_item(chan_watch_book *book, chan_watch_item *item, const editorial_pub_live *event,
                              int64_t live_utc) {
    chan_watch_policy policy = chan_watch_policy_of(book);
    memset(item, 0, sizeof *item);
    memcpy(item->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    item->live_utc = live_utc;
    item->until_utc = chan_watch_span_end(live_utc, policy.watch_days);
    item->has_until = 1;
    book->next_order += 1;
    item->order = book->next_order;
    item->channel = event->channel;
    item->state = CHAN_WATCH_STATE_WAITING;
    item->wait_s = policy.first_delay_s;
    item->fresh = 1;
    apply_link_to_item(book, item);
}

static void copy_live_remote_id(chan_watch_item *item, const editorial_pub_live *event, ev_bytes tail) {
    uint32_t total = (uint32_t)event->remote_id_bytes + (uint32_t)event->url_bytes;
    if (event->remote_id_bytes == 0 || event->remote_id_bytes > CHANNELS_REMOTE_ID_MAX) return;
    if (event->url_bytes > EDITORIAL_URL_MAX || total != tail.len || tail.bytes == NULL) return;
    chan_watch_copy_remote_id(item, tail.bytes, event->remote_id_bytes);
}

static void add_unwatched(chan_watch_book *book, const editorial_pub_live *event, int64_t live_utc, uint8_t reason) {
    uint32_t index = chan_watch_find_unwatched(book, event->pub_id);
    if (index == CHAN_WATCH_UNWATCHED_CAP) {
        index = chan_watch_alloc_unwatched_slot(book);
        if (index == CHAN_WATCH_UNWATCHED_CAP) return;
        memset(&book->unwatched[index], 0, sizeof book->unwatched[index]);
        memcpy(book->unwatched[index].pub_id, event->pub_id, CHANNELS_ID_BYTES);
        book->unwatched[index].used = 1;
    }
    book->unwatched[index].live_utc = live_utc;
    book->unwatched[index].channel = event->channel;
    book->unwatched[index].reason = reason;
    uint32_t link_idx = chan_watch_find_link(book, event->pub_id);
    if (link_idx < CHAN_WATCH_LINK_CAP) {
        memcpy(book->unwatched[index].post_id, book->links[link_idx].post_id, CHANNELS_ID_BYTES);
        book->unwatched[index].revision = book->links[link_idx].revision;
    }
}

static bool is_withdrawn(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    uint32_t index = chan_watch_find_link(book, pub_id);
    return index < CHAN_WATCH_LINK_CAP && book->links[index].withdrawn != 0;
}

static bool has_other_number(const chan_watch_item *item, const chan_watch_item *right) {
    if (item->remote_id_bytes == 0 || right->remote_id_bytes == 0) return false;
    if (item->remote_id_bytes != right->remote_id_bytes) return true;
    return memcmp(item->remote_id, right->remote_id, right->remote_id_bytes) != 0;
}

static void forget_mistyped(chan_watch_book *book, const chan_watch_item *right) {
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        if (item->state == CHAN_WATCH_STATE_NONE || item->channel != right->channel || item->revision >= right->revision) continue;
        if (memcmp(item->post_id, right->post_id, CHANNELS_ID_BYTES) != 0) continue;
        if (has_other_number(item, right)) memset(item, 0, sizeof *item);
    }
}

static void take_live_number(chan_watch_book *book, chan_watch_item *item, const editorial_pub_live *event, ev_bytes tail) {
    if (item->remote_id_bytes == 0) copy_live_remote_id(item, event, tail);
    if (event->actor == EDITORIAL_PUB_ACTOR_PERSON) forget_mistyped(book, item);
}

static void chan_watch_restart_gone_item(chan_watch_book *book, chan_watch_item *item, const ev_head *head,
                                         const editorial_pub_live *event) {
    chan_watch_policy policy = chan_watch_policy_of(book);
    bool time_known = head != NULL && head->time_us != INT64_MIN;
    if (event->actor != EDITORIAL_PUB_ACTOR_PERSON || item->state != CHAN_WATCH_STATE_GONE) return;
    if (chan_watch_item_expired(item, chan_watch_time_utc(head), time_known)) return;
    item->state = CHAN_WATCH_STATE_WAITING;
    item->gone_utc = 0;
    item->absent_count = 0;
    item->error_count = 0;
    item->error_code = 0;
    item->flying = 0;
    item->call = 0;
    item->owes_list = 0;
    item->alert_sent = 0;
    item->wait_s = policy.repeat_s;
    item->fresh = 1;
}

static void chan_watch_put_or_restart(chan_watch_book *book, const ev_head *head, const editorial_pub_live *event,
                                      ev_bytes tail) {
    int64_t live_utc = event->live_utc != 0 ? event->live_utc : chan_watch_time_utc(head);
    uint32_t index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) {
        index = chan_watch_alloc_item_slot(book);
        if (index == CHAN_WATCH_CAP) return;
        fill_watched_item(book, &book->items[index], event, live_utc);
    } else {
        chan_watch_restart_gone_item(book, &book->items[index], head, event);
    }
    take_live_number(book, &book->items[index], event, tail);
}

void chan_watch_book_on_pub_live(chan_watch_book *book, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    const chan_watch_channel *chan;
    if (!chan_watch_valid_channel(event->channel) || is_withdrawn(book, event->pub_id)) return;
    chan = &book->channels[event->channel - 1];
    if (!chan_watch_chan_watchable(chan)) {
        int64_t live_utc = event->live_utc != 0 ? event->live_utc : chan_watch_time_utc(head);
        uint8_t reason = chan->has_desc != 0 ? chan->outcome_class : CHAN_WATCH_REASON_NO_DESC;
        add_unwatched(book, event, live_utc, reason);
        return;
    }
    chan_watch_put_or_restart(book, head, event, tail);
}

void chan_watch_book_on_pub_failed(chan_watch_book *book, const ev_head *head, const editorial_pub_failed *event) {
    uint32_t index;
    (void)head;
    index = chan_watch_find_item(book, event->pub_id);
    if (index < CHAN_WATCH_CAP) memset(&book->items[index], 0, sizeof book->items[index]);
    index = chan_watch_find_unwatched(book, event->pub_id);
    if (index < CHAN_WATCH_UNWATCHED_CAP) memset(&book->unwatched[index], 0, sizeof book->unwatched[index]);
}

static bool withdrawn_matches(const uint8_t item_post[CHANNELS_ID_BYTES], uint32_t item_rev,
                              const editorial_post_withdrawn *event) {
    if (memcmp(item_post, event->post_id, CHANNELS_ID_BYTES) != 0) return false;
    return event->revision == 0 || item_rev <= event->revision;
}

static void mark_links_withdrawn(chan_watch_book *book, const editorial_post_withdrawn *event) {
    for (uint32_t index = 0; index < CHAN_WATCH_LINK_CAP; index++) {
        chan_watch_link *link = &book->links[index];
        if (link->used != 0 && withdrawn_matches(link->post_id, link->revision, event)) link->withdrawn = 1;
    }
}

void chan_watch_book_on_post_withdrawn(chan_watch_book *book, const ev_head *head, const editorial_post_withdrawn *event) {
    (void)head;
    if (!nonzero_id(event->post_id)) return;
    mark_links_withdrawn(book, event);
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        if (item->state == CHAN_WATCH_STATE_NONE) continue;
        if (withdrawn_matches(item->post_id, item->revision, event)) memset(item, 0, sizeof *item);
    }
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        chan_watch_unwatched_slot *slot = &book->unwatched[index];
        if (slot->used == 0) continue;
        if (withdrawn_matches(slot->post_id, slot->revision, event)) memset(slot, 0, sizeof *slot);
    }
}

void chan_watch_book_on_pub_due(chan_watch_book *book, const ev_head *head, const editorial_pub_due *event) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    index = chan_watch_find_link(book, event->pub_id);
    if (index == CHAN_WATCH_LINK_CAP) {
        index = chan_watch_alloc_link_slot(book);
        if (index == CHAN_WATCH_LINK_CAP) return;
        memset(&book->links[index], 0, sizeof book->links[index]);
        memcpy(book->links[index].pub_id, event->pub_id, CHANNELS_ID_BYTES);
        book->links[index].used = 1;
    }
    memcpy(book->links[index].post_id, event->post_id, CHANNELS_ID_BYTES);
    book->links[index].revision = event->revision;
}

static void fill_promoted_item(chan_watch_book *book, chan_watch_item *item, const chan_watch_unwatched_slot *slot) {
    chan_watch_policy policy = chan_watch_policy_of(book);
    memset(item, 0, sizeof *item);
    memcpy(item->pub_id, slot->pub_id, CHANNELS_ID_BYTES);
    item->live_utc = slot->live_utc;
    item->until_utc = chan_watch_span_end(slot->live_utc, policy.watch_days);
    item->has_until = 1;
    book->next_order += 1;
    item->order = book->next_order;
    item->channel = slot->channel;
    item->state = CHAN_WATCH_STATE_WAITING;
    item->wait_s = policy.first_delay_s;
    item->fresh = 1;
    apply_link_to_item(book, item);
}

static void promote_unwatched_for_channel(chan_watch_book *book, uint8_t channel) {
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        chan_watch_unwatched_slot *slot = &book->unwatched[index];
        if (slot->used == 0 || slot->channel != channel || slot->reason != CHAN_WATCH_REASON_NO_DESC) continue;
        uint32_t dest = chan_watch_alloc_item_slot(book);
        if (dest == CHAN_WATCH_CAP) return;
        fill_promoted_item(book, &book->items[dest], slot);
        memset(slot, 0, sizeof *slot);
    }
}

static void relabel_unwatched_for_channel(chan_watch_book *book, uint8_t channel, uint8_t reason) {
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        chan_watch_unwatched_slot *slot = &book->unwatched[index];
        if (slot->used != 0 && slot->channel == channel && slot->reason == CHAN_WATCH_REASON_NO_DESC) {
            slot->reason = reason;
        }
    }
}

static void watch_serves(chan_watch_channel *chan, uint8_t service) {
    if (chan->service != service) {
        chan->wait_s = 0;
        chan->fresh = 0;
    }
    chan->service = service;
}

void chan_watch_book_on_channel_desc(chan_watch_book *book, const ev_head *head, const editorial_channel_desc *event) {
    chan_watch_channel *chan;
    (void)head;
    if (!chan_watch_valid_channel(event->channel) || event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) {
        return;
    }
    if (event->service > CHANNELS_SERVICES_MAX || event->outcome_class > EDITORIAL_CLASS_DESK) return;
    chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->has_desc = 1;
    chan->mode_said = posting_channel_mode_by_descriptor(chan->mode_said, event->mode);
    chan->outcome_class = event->outcome_class;
    watch_serves(chan, posting_channel_mode_service(chan->service, event->mode, event->service));
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    if (chan_watch_chan_watchable(chan)) promote_unwatched_for_channel(book, event->channel);
    else relabel_unwatched_for_channel(book, event->channel, chan->outcome_class);
}

void chan_watch_book_on_channel_set(chan_watch_book *book, const ev_head *head, const editorial_channel_set *event) {
    chan_watch_channel *chan;
    (void)head;
    if (!chan_watch_valid_channel(event->channel) || event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) {
        return;
    }
    chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    chan->mode_said = posting_channel_mode_by_setting(chan->mode_said, event->mode);
}

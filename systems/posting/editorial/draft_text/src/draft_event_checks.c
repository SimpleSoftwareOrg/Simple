#include <stdint.h>

#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

static bool drafting_drafted_bounds(const editorial_post_drafted *event) {
    if (event->revision == 0 || event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->brand < 1u || event->brand > EDITORIAL_BRANDS_MAX || event->kind > EDITORIAL_KIND_MAX) return false;
    if (event->image_count > EDITORIAL_IMAGES_MAX) return false;
    return event->origin >= EDITORIAL_ORIGIN_SYSTEM && event->origin <= EDITORIAL_ORIGIN_PERSON;
}

bool drafting_valid_drafted(const editorial_post_drafted *event, ev_bytes tail) {
    if (!drafting_drafted_bounds(event)) return false;
    if (event->text_bytes > EDITORIAL_TEXT_MAX || !drafting_valid_tail(event->text_bytes, tail)) return false;
    return drafting_valid_lang(event->lang) && drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_stale(const editorial_post_stale *event) {
    if (event->reason < EDITORIAL_STALE_EVENT_CHANGED || event->reason > EDITORIAL_STALE_CHANNEL_DISABLED) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_scheduled(const editorial_post_scheduled *event) {
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_rejected(const editorial_post_rejected *event, ev_bytes tail) {
    if (event->note_bytes > EDITORIAL_NOTE_MAX || !drafting_valid_tail(event->note_bytes, tail)) return false;
    if (event->reason < EDITORIAL_POST_REJECT_DECLINED || event->reason > EDITORIAL_POST_REJECT_CADENCE_LIMIT) return false;
    if (event->actor < EDITORIAL_ORIGIN_SYSTEM || event->actor > EDITORIAL_ORIGIN_PERSON) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_withdrawn(const editorial_post_withdrawn *event, ev_bytes tail) {
    if (event->note_bytes > EDITORIAL_NOTE_MAX || !drafting_valid_tail(event->note_bytes, tail)) return false;
    if (event->reason < EDITORIAL_WITHDRAW_PERSON || event->reason > EDITORIAL_WITHDRAW_SUPERSEDED) return false;
    if (event->actor < EDITORIAL_ORIGIN_SYSTEM || event->actor > EDITORIAL_ORIGIN_PERSON) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_due(const editorial_pub_due *event) {
    if (event->revision == 0 || event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->attempt > EDITORIAL_ATTEMPTS_MAX) return false;
    return event->mode >= EDITORIAL_MODE_API && event->mode <= EDITORIAL_MODE_DESK;
}

bool drafting_valid_live(const editorial_pub_live *event, ev_bytes tail) {
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX || event->confirmed > 1u) return false;
    if (event->actor < EDITORIAL_PUB_ACTOR_SYSTEM || event->actor > EDITORIAL_PUB_ACTOR_WORKER) return false;
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) return false;
    if (!drafting_valid_tail((uint32_t)event->remote_id_bytes + event->url_bytes, tail)) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

bool drafting_valid_route_event(const editorial_route_set *event) {
    if (event->route_id < 1u || event->route_id > EDITORIAL_ROUTES_MAX) return false;
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->brand > EDITORIAL_BRANDS_MAX || event->kind_mask > EDITORIAL_KIND_MASK_MAX) return false;
    if (event->enabled > 1u || event->flags > EDITORIAL_ROUTE_FLAGS_ALL) return false;
    return drafting_valid_lang(event->lang) && drafting_is_zero(event->reserved, sizeof event->reserved);
}

static bool drafting_channel_bounds(const editorial_channel_set *event) {
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return false;
    if (event->enabled > 1u || event->lang_count < 1u || event->lang_count > EDITORIAL_LANGS_MAX) return false;
    return event->name_bytes >= 1u && event->name_bytes <= EDITORIAL_CHANNEL_NAME_MAX;
}

bool drafting_valid_channel_event(const editorial_channel_set *event, ev_bytes tail) {
    if (!drafting_channel_bounds(event) || !drafting_valid_tail(event->name_bytes, tail)) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}

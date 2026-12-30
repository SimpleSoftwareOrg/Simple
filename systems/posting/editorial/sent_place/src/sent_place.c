#include "lib/base/core/units.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"

int64_t sent_place_changed_utc(uint8_t stand, const posting_content_approval *found) {
    return stand == SENT_PLACE_MOVED && (found->marks & POSTING_ROUTE_PLACE_CHANGED) != 0 ? found->place_changed_us / CORE_MICROS_PER_SECOND : 0;
}

const char *sent_place_why(uint8_t stand) {
    return stand == SENT_PLACE_UNKNOWN ? "Simple no longer knows where this message was sent"
                                       : "this channel has another destination since then";
}

uint8_t sent_place_stands(const sent_place_source *source, const publications_record *record) {
    posting_content_approval found;
    if (source->content == NULL || record == NULL) return SENT_PLACE_UNKNOWN;
    if (posting_content_sent_place(source->content, record->pub_id) == NULL) return SENT_PLACE_UNKNOWN;
    if (!posting_content_approval_of(source->content, record->post_id, &found)) return SENT_PLACE_UNKNOWN;
    if (found.subject.channel != record->channel) return SENT_PLACE_UNKNOWN;
    return posting_content_place_held(source->content, record->pub_id) ? SENT_PLACE_HOLDS : SENT_PLACE_MOVED;
}

bool sent_place_of(const sent_place_source *source, const publications_record *record, message_number_service service,
                   message_number_place *dest) {
    const uint8_t stand = sent_place_stands(source, record);
    uint8_t kind = EDITORIAL_ROUTE_ID_ACCOUNT;
    const posting_route_ids *ids;
    *dest = (message_number_place){.service = service, .is_unknown = 1};
    if (stand == SENT_PLACE_UNKNOWN) return false;
    ids = posting_content_sent_place(source->content, record->pub_id);
    if (service == MESSAGE_NUMBER_BOT) kind = EDITORIAL_ROUTE_ID_CHAT;
    if (service == MESSAGE_NUMBER_FEED) kind = EDITORIAL_ROUTE_ID_PAGE;
    dest->home = posting_route_id_of(ids, kind);
    dest->location = posting_route_id_of(ids, EDITORIAL_ROUTE_ID_LOCATION);
    dest->is_unknown = stand != SENT_PLACE_HOLDS || (service == MESSAGE_NUMBER_BOT && dest->home.len == 0) ? 1u : 0u;
    return stand == SENT_PLACE_HOLDS;
}

bool sent_place_holds(const sent_place_source *source, const publications_record *record) {
    return sent_place_stands(source, record) == SENT_PLACE_HOLDS;
}

bool sent_place_channel_can(const posting_content_state *content, uint8_t channel, uint16_t flag) {
    const posting_content_channel *slot;
    if (content == NULL || channel < 1u || channel > EDITORIAL_CHANNELS_MAX) return false;
    slot = &content->channels[channel - 1u];
    return slot->has_desc != 0 && slot->desc.mode == EDITORIAL_MODE_API && (slot->desc.flags & flag) != 0;
}

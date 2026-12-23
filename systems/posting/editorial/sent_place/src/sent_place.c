#include "systems/posting/editorial/sent_place/sent_place.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"

static bool find_place(const posting_content_state *content, const publications_record *record, posting_content_approval *found) {
    if (content == NULL || record == NULL) return false;
    if (!posting_content_approval_of(content, record->post_id, found)) return false;
    if (found->subject.channel != record->channel || found->place_moved != 0) return false;
    return posting_content_place_held(content, record->pub_id);
}

bool sent_place_of(const sent_place_source *source, const publications_record *record, message_number_service service,
                   message_number_place *dest) {
    posting_content_approval found;
    uint8_t kind = EDITORIAL_ROUTE_ID_ACCOUNT;
    const posting_route_ids *ids;
    *dest = (message_number_place){.service = service, .is_unknown = 1};
    if (!find_place(source->content, record, &found)) return false;
    ids = posting_route_ids_for(&source->content->places, &found.subject);
    if (service == MESSAGE_NUMBER_BOT) kind = EDITORIAL_ROUTE_ID_CHAT;
    if (service == MESSAGE_NUMBER_FEED) kind = EDITORIAL_ROUTE_ID_PAGE;
    dest->home = posting_route_id_of(ids, kind);
    dest->location = posting_route_id_of(ids, EDITORIAL_ROUTE_ID_LOCATION);
    dest->is_unknown = service == MESSAGE_NUMBER_BOT && dest->home.len == 0 ? 1u : 0u;
    return true;
}

bool sent_place_holds(const sent_place_source *source, const publications_record *record) {
    message_number_place place;
    return sent_place_of(source, record, MESSAGE_NUMBER_NONE, &place);
}

bool sent_place_channel_can(const posting_content_state *content, uint8_t channel, uint16_t flag) {
    const posting_content_channel *slot;
    if (content == NULL || channel < 1u || channel > EDITORIAL_CHANNELS_MAX) return false;
    slot = &content->channels[channel - 1u];
    return slot->has_desc != 0 && slot->desc.mode == EDITORIAL_MODE_API && (slot->desc.flags & flag) != 0;
}

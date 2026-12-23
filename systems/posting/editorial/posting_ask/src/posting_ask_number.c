#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_number.h"

_Static_assert(MESSAGE_NUMBER_MAX == CHANNELS_CALL_REF_MAX, "a kept number fits into a call to the channel");

static message_number_service service_of(uint8_t service) {
    if (service == CHANNELS_SERVICE_BOT) return MESSAGE_NUMBER_BOT;
    if (service == CHANNELS_SERVICE_SOCIAL_FEED) return MESSAGE_NUMBER_FEED;
    return service == CHANNELS_SERVICE_BUSINESS ? MESSAGE_NUMBER_BUSINESS : MESSAGE_NUMBER_NONE;
}

static bool place_is_known(const posting_ask_run *run, const publications_record *record) {
    posting_content_approval *found = &run->scratch->approval;
    if (!posting_content_approval_of(run->facts.content, record->post_id, found)) return false;
    if (found->subject.channel != record->channel || found->place_moved != 0) return false;
    return posting_content_place_held(run->facts.content, record->pub_id);
}

static message_number_place place_of(const posting_ask_run *run, const posting_ask_number_wish *wish) {
    message_number_place place = {.service = service_of(wish->service), .is_unknown = 1};
    uint8_t kind = EDITORIAL_ROUTE_ID_ACCOUNT;
    const posting_route_ids *ids;
    if (!place_is_known(run, wish->record)) return place;
    ids = posting_route_ids_for(&run->facts.content->places, &run->scratch->approval.subject);
    if (place.service == MESSAGE_NUMBER_BOT) kind = EDITORIAL_ROUTE_ID_CHAT;
    if (place.service == MESSAGE_NUMBER_FEED) kind = EDITORIAL_ROUTE_ID_PAGE;
    place.home = posting_route_id_of(ids, kind);
    place.location = posting_route_id_of(ids, EDITORIAL_ROUTE_ID_LOCATION);
    place.is_unknown = place.service == MESSAGE_NUMBER_BOT && place.home.len == 0 ? 1u : 0u;
    return place;
}

static bool is_taken(const posting_ask_run *run, const publications_record *record, core_str_t number) {
    uint32_t count = publications_count(run->facts.pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(run->facts.pubs, index);
        if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (message_number_same(publications_remote_id(run->facts.pubs, other), number, other->channel == record->channel)) return true;
    }
    return false;
}

static core_str_t number_before_edit(const posting_ask_run *run, const publications_record *record) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(run->facts.pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(run->facts.pubs, index);
        if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE || other->channel != record->channel) continue;
        if (memcmp(other->post_id, record->post_id, EDITORIAL_ID_BYTES) != 0 || other->revision >= record->revision) continue;
        if (best == NULL || other->revision > best->revision) best = other;
    }
    return best == NULL ? (core_str_t){NULL, 0} : publications_remote_id(run->facts.pubs, best);
}

static resolve_words_no why_not(message_number_service service, message_number_why why) {
    static const resolve_words_no WORDS[] = {RESOLVE_WORDS_NO_CLEAR, RESOLVE_WORDS_NO_NUMBER, RESOLVE_WORDS_NO_OTHER_NUMBER,
                                             RESOLVE_WORDS_NO_ELSEWHERE, RESOLVE_WORDS_NO_COMPARE};
    uint32_t place = (uint32_t)why;
    if (why == MESSAGE_NUMBER_BAD && service == MESSAGE_NUMBER_FEED) return RESOLVE_WORDS_NO_FEED_NUMBER;
    if (why == MESSAGE_NUMBER_BAD && service == MESSAGE_NUMBER_BUSINESS) return RESOLVE_WORDS_NO_BUSINESS_NUMBER;
    return place < sizeof WORDS / sizeof WORDS[0] ? WORDS[place] : RESOLVE_WORDS_NO_ARGS;
}

static resolve_words_no keep_known(const posting_ask_run *run, const posting_ask_number_wish *wish, message_number *dest) {
    core_str_t known = number_before_edit(run, wish->record);
    core_str_t home = message_number_home(known);
    message_number_place place = place_of(run, wish);
    message_number_why why;
    memset(dest, 0, sizeof *dest);
    if (known.len == 0) return wish->given.message.len > 0 || wish->given.url.len > 0 ? RESOLVE_WORDS_NO_KNOWN : RESOLVE_WORDS_NO_CLEAR;
    if (home.len > 0) place.home = home;
    place.is_unknown = 0;
    why = message_number_read(&place, &wish->given, dest);
    if (why != MESSAGE_NUMBER_OK && why != MESSAGE_NUMBER_ASK) return RESOLVE_WORDS_NO_KNOWN;
    if (message_number_text(dest).len > 0 && !message_number_same(message_number_text(dest), known, true)) return RESOLVE_WORDS_NO_KNOWN;
    (void)message_number_keep(known, dest);
    return RESOLVE_WORDS_NO_CLEAR;
}

resolve_words_no posting_ask_number_of(const posting_ask_run *run, const posting_ask_number_wish *wish, message_number *dest) {
    message_number_place place;
    message_number_why why;
    if (wish->is_edit != 0) return keep_known(run, wish, dest);
    place = place_of(run, wish);
    why = message_number_read(&place, &wish->given, dest);
    if (why != MESSAGE_NUMBER_OK) return why_not(place.service, why);
    return is_taken(run, wish->record, message_number_text(dest)) ? RESOLVE_WORDS_NO_TAKEN : RESOLVE_WORDS_NO_CLEAR;
}

bool posting_ask_number_has_place(const posting_ask_run *run, const publications_record *record) {
    return place_is_known(run, record);
}

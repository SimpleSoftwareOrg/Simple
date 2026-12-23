#include <string.h>

#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

typedef struct draft_form_place {
    draft_form_request request;
    editorial_route_form_set form;
    posting_zone_setting zone;
} draft_form_place;

_Static_assert(DRAFT_FORM_TITLE_MAX == CALENDAR_TEXT_MAX, "the longest name of the calendar");
_Static_assert(sizeof(posting_route_form) == sizeof(editorial_route_form_set), "a route's form is the form as it was written");
_Static_assert(offsetof(posting_route_form, variants) == offsetof(editorial_route_form_set, variants), "both forms have one head");
_Static_assert(sizeof(posting_zone_setting) == sizeof(editorial_rule_zone_set), "a zone rule is the zone as it was written");

static posting_route_subject draft_form_subject(const draft_form_aim *aim) {
    const draft_text_input *event = aim->event;
    return (posting_route_subject){.channel = aim->channel, .brand = event->brand, .extra_brands = event->extra_brands,
                                   .kind = event->kind, .is_named = event->name.len > 0 ? 1u : 0u,
                                   .lang = {aim->lang[0], aim->lang[1]}};
}

static void draft_form_place_zone(const draft_form_aim *aim, draft_form_place *place) {
    if (aim->zone == NULL && aim->content->has_zone == 0) return;
    if (aim->zone != NULL) place->zone = *aim->zone;
    else memcpy(&place->zone, &aim->content->zone, sizeof place->zone);
    place->request.zone = &place->zone;
}

static void draft_form_place_channel(const draft_form_aim *aim, draft_form_place *place) {
    const posting_content_channel *slot;
    if (aim->channel < 1 || aim->channel > POSTING_CONTENT_CHANNELS_CAP) return;
    if (aim->desc != NULL && aim->desc->channel == aim->channel) {
        place->request.channel = aim->desc;
        return;
    }
    slot = &aim->content->channels[aim->channel - 1u];
    if (slot->has_desc != 0) place->request.channel = &slot->desc;
}

static void draft_form_place_form(const draft_form_aim *aim, draft_form_place *place) {
    posting_route_subject subject = draft_form_subject(aim);
    posting_route_form form;
    if (!posting_route_form_for(&aim->content->places, &subject, aim->change, &form)) return;
    memcpy(&place->form, &form, sizeof place->form);
    place->request.form = &place->form;
    place->request.is_story = posting_route_story_for(&aim->content->places, &subject);
    draft_form_place_zone(aim, place);
    draft_form_place_channel(aim, place);
}

static bool draft_form_find_place(const draft_form_aim *aim, draft_form_place *place) {
    memset(place, 0, sizeof *place);
    if (aim == NULL || aim->event == NULL) return false;
    place->request.event = aim->event;
    memcpy(place->request.lang, aim->lang, sizeof place->request.lang);
    if (aim->content != NULL) draft_form_place_form(aim, place);
    return true;
}

draft_form_status draft_form_build_for(const draft_form_aim *aim, draft_form_room *room, draft_form_draft *out) {
    draft_form_place place;
    return draft_form_build(draft_form_find_place(aim, &place) ? &place.request : NULL, room, out);
}

bool draft_form_source_hash_for(const draft_form_aim *aim, uint8_t out[EDITORIAL_HASH_BYTES]) {
    draft_form_place place;
    return draft_form_find_place(aim, &place) && draft_form_source_hash(&place.request, out);
}

uint16_t draft_form_used_fields_for(const draft_form_aim *aim, uint8_t image_count) {
    draft_form_place place;
    return draft_form_find_place(aim, &place) ? draft_form_used_fields(&place.request, image_count) : 0;
}

draft_form_status draft_form_check_for(const draft_form_aim *aim) {
    draft_form_place place;
    return draft_form_check(draft_form_find_place(aim, &place) ? &place.request : NULL);
}

void draft_form_fill(const draft_form_draft *draft, editorial_draft_wanted *wanted) {
    memcpy(wanted->source_hash, draft->source_hash, sizeof wanted->source_hash);
    memcpy(wanted->images, draft->images, sizeof wanted->images);
    wanted->text_bytes = draft->text_bytes;
    wanted->image_count = draft->image_count;
}

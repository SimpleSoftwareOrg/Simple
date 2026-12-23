#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

typedef struct draft_form_mark {
    uint8_t first[EDITORIAL_HASH_BYTES];
    uint8_t second[EDITORIAL_HASH_BYTES];
    uint8_t link[EDITORIAL_HASH_BYTES];
    editorial_route_form_set form;
    uint32_t text_max;
    uint32_t caption_max;
    uint16_t flags;
    uint8_t letters;
    uint8_t image_max;
    post_local_date date;
} draft_form_mark;

_Static_assert(sizeof(draft_form_mark) == 256, "draft_form_mark has no spare bytes");

static void draft_form_mark_channel(const draft_form_request *request, draft_form_mark *mark) {
    const editorial_channel_desc *channel = request->channel;
    if (channel == NULL) return;
    mark->text_max = channel->text_max_chars;
    mark->caption_max = channel->caption_max_chars;
    mark->flags = drafting_u16_of(channel->flags & (uint32_t)EDITORIAL_CHAN_TEXT_UNLIMITED);
    mark->letters = draft_form_counts_letters(request) ? 1u : 0u;
}

static void draft_form_mark_date(const draft_form_request *request, draft_form_mark *mark) {
    if ((request->form->parts & EDITORIAL_FORM_PART_DATE) == 0 || request->event->has_core == 0) return;
    if (request->zone == NULL) return;
    if (!posting_zone_local_date(request->zone, request->event->start_utc, &mark->date)) {
        memset(&mark->date, 0, sizeof mark->date);
    }
}

static bool draft_form_hash_form(const draft_form_request *request, uint8_t out[EDITORIAL_HASH_BYTES]) {
    bool bulgarian = drafting_is_bg(request->lang);
    draft_form_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.form = *request->form;
    mark.form.route_id = 0;
    if (!draft_form_hash_language(request, bulgarian, mark.first)) return false;
    if (draft_form_two_languages(request) && !draft_form_hash_language(request, !bulgarian, mark.second)) return false;
    if (!sha256_of(request->link.len > 0 ? request->link.ptr : "", request->link.len, mark.link)) return false;
    draft_form_mark_channel(request, &mark);
    mark.image_max = draft_form_image_max(request);
    draft_form_mark_date(request, &mark);
    return sha256_of(&mark, sizeof mark, out);
}

bool draft_form_source_hash(const draft_form_request *request, uint8_t out[EDITORIAL_HASH_BYTES]) {
    if (request == NULL || request->event == NULL || out == NULL) return false;
    if (request->link.len > DRAFT_FORM_LINK_MAX || (request->link.len > 0 && request->link.ptr == NULL)) return false;
    if (draft_form_removed(request)) return draft_form_hash_language(request, drafting_is_bg(request->lang), out);
    return editorial_route_form_valid(request->form) && draft_form_hash_form(request, out);
}

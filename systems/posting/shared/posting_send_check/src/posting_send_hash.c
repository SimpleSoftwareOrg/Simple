#include <string.h>

#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"

static bool pc_content_digest(const posting_send_facts *facts, const posting_book_post *post,
                              uint8_t out[POSTING_APPROVAL_CONTENT_BYTES]) {
    core_str_t urls[POSTING_PICTURES_PER_POST];
    posting_approval_content content = {.text = post->text, .text_bytes = post->text_bytes, .image_count = post->image_count,
                                 .images = post->images, .image_urls = urls, .lang = {post->lang[0], post->lang[1]}};
    if (post->image_count > POSTING_PICTURES_PER_POST) return false;
    posting_pictures_addresses(posting_send_pictures_of(facts, post->event_id), post->images, post->image_count, urls);
    return posting_approval_content_hash(&content, out);
}

static void pc_event_facts(const posting_event_book_event *event, posting_approval_facts *facts) {
    if (event == NULL) return;
    if (event->has_name != 0) facts->title = (core_str_t){event->name, event->name_len};
    if (event->has_core == 0) return;
    facts->start_utc = event->start_utc;
    facts->end_utc = event->end_utc;
    facts->has_event = 1u;
}

void posting_send_note_button(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    const posting_event_book_event *event = posting_send_event_of(facts, post);
    const posting_route_ids *ids = posting_send_ids_for(facts, post);
    const core_str_t slug = event == NULL ? (core_str_t){NULL, 0} : (core_str_t){event->slug, event->slug_len};
    core_str_t base = {NULL, 0};
    if (!posting_approval_has_no_event(post->event_id)) base = posting_route_id_of(ids, POSTING_SEND_ROUTE_ID_BUTTON);
    posting_content_button_of(base, slug, &dest->current);
}

bool posting_send_hash(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    uint8_t content[POSTING_APPROVAL_CONTENT_BYTES];
    posting_approval_facts covered = {.content = content, .sends_event = facts->channel.sends_event};
    posting_send_note_button(facts, post, dest);
    covered.button_status = dest->current.status;
    covered.button = (core_str_t){dest->current.address, dest->current.len};
    covered.has_event = posting_approval_has_no_event(post->event_id) ? 0u : 1u;
    pc_event_facts(posting_send_event_of(facts, post), &covered);
    return pc_content_digest(facts, post, content) && posting_approval_hash(&covered, dest->hash) &&
           posting_approval_around(&covered, dest->around);
}

void posting_send_keep_hash(const posting_send_facts *facts, posting_book_post *post) {
    posting_content_approval fresh;
    memset(&fresh, 0, sizeof fresh);
    memset(&post->kept, 0, sizeof post->kept);
    if (post->used == 0 || post->has_approval == 0) return;
    post->kept.state = posting_send_hash(facts, post, &fresh) ? POSTING_BOOK_KEPT_HASH : POSTING_BOOK_KEPT_NO_HASH;
    memcpy(post->kept.hash, fresh.hash, sizeof post->kept.hash);
    memcpy(post->kept.around, fresh.around, sizeof post->kept.around);
}

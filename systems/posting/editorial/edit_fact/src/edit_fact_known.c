#include <string.h>

#include "systems/posting/editorial/edit_fact/edit_fact.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"

void edit_fact_approval(editorial_approve_wanted *wanted, const editorial_post_approved *fact) {
    memset(wanted, 0, sizeof *wanted);
    memcpy(wanted->post_id, fact->post_id, EDITORIAL_ID_BYTES);
    wanted->revision = fact->revision;
    wanted->person = fact->person;
    memcpy(wanted->content_hash, fact->content_hash, EDITORIAL_HASH_BYTES);
    wanted->actor = POSTS_ACTOR_PERSON;
}

uint16_t edit_fact_used_fields(const edit_fact_sources *facts, const posts_entry *entry, uint8_t *has_used) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    if (entry->has_used_fields != 0) {
        *has_used = 1u;
        return entry->used_fields;
    }
    return drafting_known_used_fields(drafting_event_find(facts->drafting, entry->event_id), aim, entry->image_count, has_used);
}

void edit_fact_note_today(const edit_fact_sources *facts, const posts_entry *entry, editorial_post_drafted *fact) {
    draft_form_aim aim = {.content = facts->content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event = drafting_event_find(facts->drafting, entry->event_id);
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (event != NULL && event->has_core != 0 && drafting_source_hash(event, aim, now)) memcpy(fact->source_hash, now, sizeof now);
}

void edit_fact_of_edit(editorial_post_drafted *fact, const editorial_posting_edit_blob *event, const posts_entry *entry) {
    edit_fact_copy_identity(fact, entry);
    fact->revision = event->revision;
    fact->editor = event->call.ticket.person;
    fact->text_bytes = event->text_bytes;
    fact->image_count = event->has_images != 0 ? event->image_count : entry->image_count;
    memcpy(fact->images, event->has_images != 0 ? event->images : entry->images, EDITORIAL_IMAGES_BYTES);
}

editorial_post_stale edit_fact_stale(const posts_entry *entry, uint64_t seq) {
    editorial_post_stale stale = {.cause_event_seq = seq, .revision = entry->revision, .reason = EDITORIAL_STALE_PERSON_EDITS};
    memcpy(stale.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    return stale;
}

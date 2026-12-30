#include <string.h>

#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"

static const char OTHER_PICTURE_WORDS[] =
    "Refused: the post below already uses another picture under this key; give that same picture, or choose a new key.\n";

const posts_entry *posting_compose_next_sharer(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                               size_t *cursor) {
    while (*cursor < POSTS_CAP) {
        const posts_entry *entry = &run->posts->entries[*cursor];
        *cursor += 1u;
        if (entry->state == 0 || entry->image_count == 0) continue;
        if (memcmp(entry->event_id, event_id, EDITORIAL_ID_BYTES) == 0) return entry;
    }
    return NULL;
}

bool posting_compose_key_keeps_picture(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                       core_str_t address) {
    size_t cursor = 0;
    const posts_entry *entry = posting_compose_next_sharer(run, event_id, &cursor);
    core_str_t held = posting_pictures_pick(posting_content_pictures_of(run->content, event_id), core_str_from_cstr("poster"));
    posting_compose_answer answer = {.words = core_str_from_cstr(OTHER_PICTURE_WORDS),
                                     .audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION};
    if (entry == NULL || held.len == 0) return true;
    if (held.len == address.len && memcmp(held.ptr, address.ptr, held.len) == 0) return true;
    answer.post_id = entry->post_id;
    posting_compose_answer_call(run, &answer);
    return false;
}

uint8_t posting_compose_approve_verdict(const posting_compose_run *run, const posts_entry *entry) {
    const posting_view_facts facts = {.posts = run->posts, .pubs = run->publications, .drafting = run->drafting,
                                      .alerts = run->alerts, .marks = run->marks, .content = run->content,
                                      .follow = run->follow, .rules = run->rules,
                                      .approve_ask = &run->scratch->approve_ask, .now_utc = run->now_utc};
    return posting_facts_may_approve(&facts, entry);
}

static const char *clause_of(const posting_compose_run *run, const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_DRAFT) {
        uint8_t verdict = posting_compose_approve_verdict(run, entry);
        if (verdict == POSTING_APPROVE_TAKES) return "draft; show it and approve it with the new content hash";
        if (verdict == POSTING_APPROVE_REFUSES) {
            return "draft; look at it with show; `approve` refuses this post now, and show says why";
        }
        return "draft; look at it with show";
    }
    if (entry->state == EDITORIAL_POST_STALE_STATE) return "stale, will not be sent; use edit, then approve it";
    if (entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE) {
        return "was approved, will not be sent; use edit, approve it and schedule it again";
    }
    return "rejected or withdrawn, will not be sent";
}

static core_str_t channel_name_of(const drafting_state *drafting, uint8_t channel) {
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &drafting->channels[slot];
        if (found->used == 0 || found->channel != channel) continue;
        if (found->name_bytes > EDITORIAL_CHANNEL_NAME_MAX) break;
        return (core_str_t){found->name, found->name_bytes};
    }
    return (core_str_t){NULL, 0};
}

static void list_line(const posting_compose_run *run, const posts_entry *entry) {
    posting_compose_shared *shared = &run->scratch->shared;
    posting_compose_line *line;
    if (shared->count < POSTING_COMPOSE_LISTED) {
        line = &shared->lines[shared->count];
        line->post_id = entry->post_id;
        line->clause = clause_of(run, entry);
        line->channel = entry->channel;
        line->channel_name = channel_name_of(run->drafting, entry->channel);
        memcpy(line->lang, entry->lang, EDITORIAL_LANG_BYTES);
    }
    shared->count += 1u;
}

uint32_t posting_compose_list_sharers(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    size_t cursor = 0;
    const posts_entry *entry = posting_compose_next_sharer(run, event_id, &cursor);
    memset(&run->scratch->shared, 0, sizeof run->scratch->shared);
    while (entry != NULL) {
        list_line(run, entry);
        entry = posting_compose_next_sharer(run, event_id, &cursor);
    }
    return run->scratch->shared.count;
}

#include "systems/posting/editorial/posts/tests/posts_match_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum { POSTS_MATCH_ROOM = 224 + 64, POSTS_MATCH_TOUCHED = 160 };

posting_content_state posts_match_content;
static uint64_t posts_match_seq;
static _Alignas(8) unsigned char posts_match_room[POSTS_MATCH_ROOM];

void posts_match_reset(void) {
    memset(test_state.entries, 0, POSTS_MATCH_TOUCHED * sizeof test_state.entries[0]);
    for (size_t slot = 0; slot < POSTS_MATCH_TOUCHED; slot++) memset(test_state.texts[slot], 0, EDITORIAL_TEXT_MAX);
    memset(test_state.events, 0, sizeof test_state.events);
    memset(&test_state.pictures, 0, sizeof test_state.pictures);
    memset(&test_state.times, 0, sizeof test_state.times);
    test_state.next_image_order = 0;
    test_state.count = 0;
    test_state.unapplied = 0;
    memset(&posts_match_content, 0, sizeof posts_match_content);
    posts_match_seq = 0;
}

static void posts_match_into(const ev_selector *selector, void *state, const ev_head *head, const void *payload) {
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == head->kind && head->len >= fold->least) fold->fold(state, head, payload);
    }
}

posts_match_refused posts_match_fold(uint16_t kind, const void *payload, uint32_t len) {
    posts_match_refused before = {.posts = test_state.unapplied, .content = posts_match_content.unapplied};
    ev_head head = {.len = len, .kind = kind, .time_us = 1800000000000000LL};
    posts_match_seq += 1u;
    head.seq = posts_match_seq;
    posts_match_into(&posts_module.selectors[0], &test_state, &head, payload);
    posts_match_into(&posting_content_module.selectors[0], &posts_match_content, &head, payload);
    return (posts_match_refused){.posts = test_state.unapplied - before.posts,
                                 .content = posts_match_content.unapplied - before.content};
}

posts_match_refused posts_match_list(uint16_t kind, const pictures_kit_list *list) {
    return posts_match_fold(kind, list->bytes, list->len);
}

posts_match_refused posts_match_picture(uint32_t event_number, const char *address) {
    static pictures_kit_list list;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, event_number, false);
    pictures_kit_start(&list, event_id);
    if (address != NULL) pictures_kit_add(&list, "square", address);
    return posts_match_list(EDITORIAL_POST_IMAGES_SET, &list);
}

bool posts_match_post(uint32_t post_number, uint32_t revision, uint32_t event_number, bool has_event) {
    static posts_draft_req draft;
    posts_match_refused refused;
    draft = test_draft_req(post_number, revision, POSTS_ACTOR_PERSON, "Evening");
    pictures_kit_id(draft.fact.event_id, event_number, has_event);
    memcpy(posts_match_room, &draft.fact, sizeof draft.fact);
    memcpy(posts_match_room + sizeof draft.fact, "Evening", 7);
    refused = posts_match_fold(EDITORIAL_POST_DRAFTED, posts_match_room, sizeof draft.fact + 7u);
    return refused.posts == 0 && refused.content == 0;
}

const posts_entry *posts_match_entry(uint32_t post_number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    test_make_id(post_id, 0xA0, post_number);
    return posts_find(&test_state, post_id);
}

bool posts_match_same_hash(uint32_t post_number) {
    const posts_entry *entry = posts_match_entry(post_number);
    uint8_t whole[EDITORIAL_HASH_BYTES];
    uint8_t shown[EDITORIAL_HASH_BYTES];
    uint8_t content[EDITORIAL_HASH_BYTES];
    posting_approval_facts facts = {.content = content};
    if (entry == NULL || !posts_post_content_hash(&test_state, entry->post_id, content)) return false;
    if (memcmp(content, entry->content_hash, sizeof content) != 0) return false;
    facts.has_event = posting_approval_has_no_event(entry->event_id) ? 0u : 1u;
    if (!posting_approval_hash(&facts, whole)) return false;
    if (!posting_content_kit_hash(&posts_match_content, entry->post_id, shown)) return false;
    return memcmp(whole, shown, sizeof whole) == 0;
}

static posts_match_refused posts_match_live(const posts_entry *entry) {
    editorial_pub_due due = {.due_utc = 1800001000, .revision = entry->revision, .attempt = 1, .channel = entry->channel, .mode = 1};
    editorial_pub_live live = {.live_utc = 1800001000, .channel = entry->channel, .actor = 3, .confirmed = 1};
    posts_match_refused refused;
    rigor_require(publications_key(entry->post_id, entry->revision, entry->channel, live.pub_id));
    memcpy(due.pub_id, live.pub_id, sizeof due.pub_id);
    memcpy(due.post_id, entry->post_id, sizeof due.post_id);
    refused = posts_match_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    if (refused.posts != 0 || refused.content != 0) return refused;
    return posts_match_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static posts_match_refused posts_match_close(const posts_entry *entry, uint8_t target) {
    editorial_post_rejected rejected = {.revision = entry->revision, .person = 9, .reason = EDITORIAL_POST_REJECT_DECLINED,
                                       .actor = POSTS_ACTOR_PERSON};
    editorial_post_withdrawn withdrawn = {.revision = entry->revision, .person = 9, .reason = EDITORIAL_WITHDRAW_PERSON,
                                         .actor = POSTS_ACTOR_PERSON};
    editorial_post_stale stale = {.revision = entry->revision, .reason = 1};
    memcpy(rejected.post_id, entry->post_id, sizeof rejected.post_id);
    memcpy(withdrawn.post_id, entry->post_id, sizeof withdrawn.post_id);
    memcpy(stale.post_id, entry->post_id, sizeof stale.post_id);
    if (target == EDITORIAL_POST_REJECTED_STATE) return posts_match_fold(EDITORIAL_POST_REJECTED, &rejected, sizeof rejected);
    if (target == EDITORIAL_POST_STALE_STATE) return posts_match_fold(EDITORIAL_POST_STALE, &stale, sizeof stale);
    return posts_match_fold(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static posts_match_refused posts_match_open(const posts_entry *entry, uint8_t target) {
    editorial_post_approved approved = {.revision = entry->revision, .person = 9};
    editorial_post_scheduled scheduled = {.due_utc = 1800001000, .revision = entry->revision, .channel = entry->channel};
    memcpy(approved.post_id, entry->post_id, sizeof approved.post_id);
    memcpy(scheduled.post_id, entry->post_id, sizeof scheduled.post_id);
    rigor_require(posting_content_kit_hash(&posts_match_content, entry->post_id, approved.content_hash));
    if (target == EDITORIAL_POST_APPROVED_STATE) return posts_match_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved);
    return posts_match_fold(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled);
}

bool posts_match_move(uint32_t post_number, uint8_t target) {
    const posts_entry *entry = posts_match_entry(post_number);
    posts_match_refused refused;
    if (entry == NULL) return false;
    if (target == 0) refused = posts_match_live(entry);
    else if (target == EDITORIAL_POST_APPROVED_STATE || target == EDITORIAL_POST_SCHEDULED_STATE) refused = posts_match_open(entry, target);
    else refused = posts_match_close(entry, target);
    return refused.posts == 0 && refused.content == 0 && (target == 0 || entry->state == target);
}

#include <string.h>

#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

typedef struct posting_compose_told {
    const char *words;
    const char *next;
} posting_compose_told;

static const char GONE_WORDS[] = "Refused: there is no such post; use waiting to find its post_id.\n";
static const char EVENT_WORDS[] =
    "Refused: this post belongs to a calendar event; change the picture on the event, not here.\n";
static const char LIVE_WORDS[] =
    "Nothing was changed: this post is already live, and a new picture does not reach it.\n";
static const char BUSY_WORDS[] =
    "Nothing was changed: this post is being sent or may already be out; look at show and at the channel first.\n";
static const char CLOSED_WORDS[] =
    "Nothing was changed: this post is rejected or withdrawn; use edit to make it a draft again, then replace the picture.\n";
static const char UNNAMED_WORDS[] =
    "Refused: this post has no single picture to replace; withdraw it and compose it again with image_url under a new key.\n";
static const char SAME_WORDS[] = "Nothing was changed: the post already has this picture address.\n";

static const char SHARED_OUT_WORDS[] =
    "Nothing was changed: the post below shares this picture and is live or may be going out; "
    "compose under a new key for another picture.\n";
static const char SHARED_UNNAMED_WORDS[] =
    "Nothing was changed: the post below uses other pictures under this key; compose under a new key for another picture.\n";
static const char SHARED_NEXT[] =
    "next: open this address once and look at the picture; then do for each post what its line says\n";

static const posting_compose_told TOLD_DRAFT = {
    .words = "The picture is replaced; the post is still a draft.\n",
    .next = "next: open this address once and look at the picture before you approve; show gives the new content hash\n"};
static const posting_compose_told TOLD_DRAFT_REFUSED = {
    .words = "The picture is replaced; the post is still a draft.\n",
    .next = "next: open this address once and look at the picture; look at it with show; "
            "`approve` refuses this post now, and show says why\n"};
static const posting_compose_told TOLD_DRAFT_UNKNOWN = {
    .words = "The picture is replaced; the post is still a draft.\n",
    .next = "next: open this address once and look at the picture; look at it with show\n"};
static const posting_compose_told TOLD_STALE = {
    .words = "The picture is replaced; the post is stale, so nothing will be sent.\n",
    .next = "next: open this address once and look at the picture; then use edit with the text and approve it\n"};
static const posting_compose_told TOLD_APPROVED = {
    .words = "The picture is replaced and the old approval no longer holds, so nothing will be sent.\n",
    .next = "next: open this address once and look at the picture; then use edit with the same text, approve it "
            "and schedule it again\n"};

static bool refuse_post(const posting_compose_run *run, const uint8_t *post_id, uint8_t reason, const char *words) {
    posting_compose_answer answer = {.words = core_str_from_cstr(words), .post_id = post_id,
                                     .audit_outcome = POSTING_AUDIT_REFUSED, .reason = reason};
    posting_compose_answer_call(run, &answer);
    return false;
}

static bool published_as(const posting_compose_run *run, const uint8_t *post_id, uint8_t state) {
    uint32_t count = publications_count(run->publications);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(run->publications, index);
        if (record == NULL || record->state != state) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool may_be_out(const posting_compose_run *run, const uint8_t *post_id) {
    return published_as(run, post_id, EDITORIAL_PUB_IN_FLIGHT_STATE) ||
           published_as(run, post_id, EDITORIAL_PUB_UNKNOWN_STATE) ||
           published_as(run, post_id, EDITORIAL_PUB_WAITS_PERSON_STATE);
}

static bool names_one_poster(const posts_entry *entry) {
    static const char name[POSTING_PICTURES_NAME_BYTES] = {'p', 'o', 's', 't', 'e', 'r'};
    return entry->image_count == 1u && memcmp(entry->images, name, sizeof name) == 0;
}

static bool post_open(const posting_compose_run *run, const posts_entry *entry, const uint8_t *post_id) {
    if (!posting_approval_has_no_event(entry->event_id)) {
        return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, EVENT_WORDS);
    }
    if (entry->is_live != 0 || published_as(run, post_id, EDITORIAL_PUB_LIVE_STATE)) {
        return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, LIVE_WORDS);
    }
    if (may_be_out(run, post_id)) return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, BUSY_WORDS);
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) {
        return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, CLOSED_WORDS);
    }
    if (names_one_poster(entry)) return true;
    return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, UNNAMED_WORDS);
}

static bool address_is_new(const posting_compose_run *run, const posts_entry *entry, const uint8_t *post_id) {
    posting_pictures_list held = posting_content_pictures_of(run->content, entry->event_id);
    posting_pictures_change change = posting_pictures_change_of(&run->scratch->picture_set, &run->scratch->picture,
                                                                sizeof run->scratch->picture);
    if (posting_pictures_would_change(held, entry->images, entry->image_count, &change)) return true;
    return refuse_post(run, post_id, POSTING_REASON_BAD_TRANSITION, SAME_WORDS);
}

static const posting_compose_told *told_for(const posting_compose_run *run, const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_DRAFT) {
        uint8_t verdict = posting_compose_approve_verdict(run, entry);
        if (verdict == POSTING_APPROVE_TAKES) return &TOLD_DRAFT;
        if (verdict == POSTING_APPROVE_REFUSES) return &TOLD_DRAFT_REFUSED;
        return &TOLD_DRAFT_UNKNOWN;
    }
    return entry->state == EDITORIAL_POST_STALE_STATE ? &TOLD_STALE : &TOLD_APPROVED;
}

static bool is_closed(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static bool sharer_allows(const posting_compose_run *run, const posts_entry *entry, core_str_t address) {
    if (entry->is_live != 0 || published_as(run, entry->post_id, EDITORIAL_PUB_LIVE_STATE) || may_be_out(run, entry->post_id)) {
        return refuse_post(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, SHARED_OUT_WORDS);
    }
    if (is_closed(entry)) return true;
    if (!names_one_poster(entry)) {
        return refuse_post(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, SHARED_UNNAMED_WORDS);
    }
    return posting_compose_picture_allowed(run, address, entry->channel, entry->post_id);
}

static bool sharers_allow(const posting_compose_run *run, const posts_entry *target, core_str_t address) {
    size_t cursor = 0;
    const posts_entry *entry = posting_compose_next_sharer(run, target->event_id, &cursor);
    while (entry != NULL) {
        if (entry != target && !sharer_allows(run, entry, address)) return false;
        entry = posting_compose_next_sharer(run, target->event_id, &cursor);
    }
    return true;
}

static void store_picture(const posting_compose_run *run, const posting_compose_input *input, const posts_entry *entry) {
    const posting_compose_told *told = told_for(run, entry);
    posting_compose_answer answer = {.words = core_str_from_cstr(told->words), .next = core_str_from_cstr(told->next),
                                     .picture = input->image, .post_id = input->post_id,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED, .reason = POSTING_REASON_OK};
    if (posting_compose_list_sharers(run, entry->event_id) > 1u) {
        answer.words = (core_str_t){NULL, 0};
        answer.post_id = NULL;
        answer.shared = &run->scratch->shared;
        answer.next = core_str_from_cstr(SHARED_NEXT);
    }
    if (!posting_compose_store_picture(run)) return;
    posting_compose_answer_call(run, &answer);
}

void posting_compose_replace(const posting_compose_run *run, const posting_compose_input *input) {
    const posts_entry *entry = posts_find(run->posts, input->post_id);
    if (entry == NULL) {
        posting_compose_answer answer = {.words = core_str_from_cstr(GONE_WORDS), .audit_outcome = POSTING_AUDIT_NOT_FOUND,
                                         .reason = POSTING_REASON_POST_NOT_FOUND};
        posting_compose_answer_call(run, &answer);
        return;
    }
    if (!post_open(run, entry, input->post_id)) return;
    if (!posting_compose_picture_allowed(run, input->image, entry->channel, NULL)) return;
    if (!sharers_allow(run, entry, input->image)) return;
    if (!posting_compose_picture_ready(run, entry->event_id, input->image)) return;
    if (address_is_new(run, entry, input->post_id)) store_picture(run, input, entry);
}

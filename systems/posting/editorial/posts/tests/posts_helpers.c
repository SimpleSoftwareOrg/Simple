#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

enum { EVENT_TAG = 0xE0, POST_TAG = 0xA0, BUFFER_BYTES = 224 + 8192 };

posts_state test_state;
static unsigned char fold_buffer[BUFFER_BYTES];

static uint16_t checked_u16(size_t value) {
    uint16_t narrowed = 0;
    if (value <= UINT16_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

static uint32_t checked_u32(size_t value) {
    uint32_t narrowed = 0;
    if (value <= UINT32_MAX) memcpy(&narrowed, &value, sizeof narrowed);
    return narrowed;
}

void test_reset(void) {
    posts_init(&test_state);
}

void test_make_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    uint8_t bytes[4];
    memcpy(bytes, &number, sizeof bytes);
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = bytes[3];
    out[13] = bytes[2];
    out[14] = bytes[1];
    out[15] = bytes[0];
}

void test_set_image(char images[EDITORIAL_IMAGES_BYTES], uint8_t slot, const char *name) {
    size_t len = strlen(name);
    if (slot >= EDITORIAL_IMAGES_MAX || len > EDITORIAL_IMAGE_NAME_BYTES) return;
    memset(images + (size_t)slot * EDITORIAL_IMAGE_NAME_BYTES, 0, EDITORIAL_IMAGE_NAME_BYTES);
    memcpy(images + (size_t)slot * EDITORIAL_IMAGE_NAME_BYTES, name, len);
}

static void fill_draft_meta(editorial_post_drafted *fact, uint32_t number, uint32_t revision, uint8_t actor) {
    uint8_t raw_num[4];
    memcpy(raw_num, &number, sizeof raw_num);
    test_make_id(fact->post_id, POST_TAG, number);
    test_make_id(fact->event_id, EVENT_TAG, number);
    fact->event_start_utc = 1800000000 + (int64_t)number * 3600;
    fact->revision = revision;
    fact->editor = actor == POSTS_ACTOR_PERSON ? 42 : 0;
    fact->channel = 1;
    fact->brand = 1;
    fact->kind = 1;
    fact->image_count = 1;
    fact->lang[0] = 'e';
    fact->lang[1] = 'n';
    fact->origin = actor;
    fact->source_hash[0] = raw_num[0];
    test_set_image(fact->images, 0, "square");
}

posts_draft_req test_draft_req(uint32_t number, uint32_t revision, uint8_t actor, const char *text) {
    posts_draft_req request;
    size_t len = text == NULL ? 0 : strlen(text);
    memset(&request, 0, sizeof request);
    fill_draft_meta(&request.fact, number, revision, actor);
    request.fact.text_bytes = checked_u16(len);
    request.text = text;
    request.actor = actor;
    return request;
}

bool test_draft_hash(const posts_draft_req *request, uint8_t out[EDITORIAL_HASH_BYTES]) {
    posts_content_ref ref;
    memset(&ref, 0, sizeof ref);
    ref.text = request->text;
    ref.text_bytes = request->fact.text_bytes;
    ref.image_count = request->fact.image_count;
    ref.images = request->fact.images;
    ref.lang[0] = request->fact.lang[0];
    ref.lang[1] = request->fact.lang[1];
    return posts_content_hash(&ref, out);
}

bool test_fold_draft(const posts_draft_req *request, int64_t time_us, uint64_t seq) {
    ev_head head = {.len = checked_u32(sizeof request->fact + request->fact.text_bytes),
                    .kind = EDITORIAL_POST_DRAFTED, .seq = seq, .time_us = time_us};
    memcpy(fold_buffer, &request->fact, sizeof request->fact);
    if (request->fact.text_bytes > 0 && request->text != NULL) {
        memcpy(fold_buffer + sizeof request->fact, request->text, request->fact.text_bytes);
    }
    return posts_fold(&test_state, &head, fold_buffer);
}

bool test_fold_fixed(uint16_t kind, const void *body, uint32_t body_len, uint64_t seq) {
    ev_head head = {.len = body_len, .kind = kind, .seq = seq, .time_us = 1000 + (int64_t)seq};
    return posts_fold(&test_state, &head, body);
}

bool test_fold_note(uint16_t kind, const void *body, uint32_t body_len, const char *note) {
    uint32_t note_len = note == NULL ? 0 : checked_u32(strlen(note));
    ev_head head = {.len = body_len + note_len, .kind = kind, .seq = 50, .time_us = 5000};
    memcpy(fold_buffer, body, body_len);
    if (note_len > 0) memcpy(fold_buffer + body_len, note, note_len);
    return posts_fold(&test_state, &head, fold_buffer);
}

bool test_approval_hash(const uint8_t content[EDITORIAL_HASH_BYTES], uint8_t out[EDITORIAL_HASH_BYTES]) {
    posting_approval_facts facts = {.content = content};
    return posting_approval_hash(&facts, out);
}

posts_approve_req test_approve_req(uint32_t number, uint32_t revision, uint32_t person, uint16_t cut_mask) {
    posts_approve_req request;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    memset(&request, 0, sizeof request);
    test_make_id(post_id, POST_TAG, number);
    memcpy(request.fact.post_id, post_id, EDITORIAL_ID_BYTES);
    request.fact.revision = revision;
    request.fact.person = person;
    entry = posts_find(&test_state, post_id);
    if (entry != NULL) rigor_require(test_approval_hash(entry->content_hash, request.fact.content_hash));
    request.cut_mask = cut_mask;
    request.actor = POSTS_ACTOR_PERSON;
    return request;
}

posts_reject_req test_reject_req(uint32_t number, uint32_t revision, uint8_t actor, const char *note) {
    posts_reject_req request;
    memset(&request, 0, sizeof request);
    test_make_id(request.fact.post_id, POST_TAG, number);
    request.fact.revision = revision;
    request.fact.person = actor == POSTS_ACTOR_PERSON ? 11 : 0;
    request.fact.note_bytes = note == NULL ? 0 : checked_u16(strlen(note));
    request.fact.reason = EDITORIAL_POST_REJECT_DECLINED;
    request.fact.actor = actor;
    request.note = note;
    request.actor = actor;
    return request;
}

posts_withdraw_req test_withdraw_req(uint32_t number, uint32_t revision, uint8_t actor, const char *note) {
    posts_withdraw_req request;
    memset(&request, 0, sizeof request);
    test_make_id(request.fact.post_id, POST_TAG, number);
    request.fact.revision = revision;
    request.fact.person = actor == POSTS_ACTOR_PERSON ? 12 : 0;
    request.fact.note_bytes = note == NULL ? 0 : checked_u16(strlen(note));
    request.fact.reason = actor == POSTS_ACTOR_PERSON ? EDITORIAL_WITHDRAW_PERSON : EDITORIAL_WITHDRAW_EVENT_REMOVED;
    request.fact.actor = actor;
    request.note = note;
    request.actor = actor;
    return request;
}

posts_stale_req test_stale_req(uint32_t number, uint32_t revision, uint8_t actor, uint8_t reason) {
    posts_stale_req request;
    memset(&request, 0, sizeof request);
    test_make_id(request.fact.post_id, POST_TAG, number);
    request.fact.cause_event_seq = 900;
    request.fact.revision = revision;
    request.fact.reason = reason;
    request.actor = actor;
    return request;
}

posts_schedule_req test_schedule_req(uint32_t number, uint32_t revision, uint8_t actor, int64_t due_utc) {
    posts_schedule_req request;
    memset(&request, 0, sizeof request);
    test_make_id(request.fact.post_id, POST_TAG, number);
    request.fact.due_utc = due_utc;
    request.fact.revision = revision;
    request.fact.channel = 1;
    request.actor = actor;
    return request;
}

static bool seed_closed_state(uint32_t number, uint8_t target_state, uint64_t seq) {
    if (target_state == EDITORIAL_POST_STALE_STATE) {
        posts_stale_req stale = test_stale_req(number, 1, POSTS_ACTOR_SYSTEM, EDITORIAL_STALE_EVENT_CHANGED);
        return test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, seq + 1);
    }
    if (target_state == EDITORIAL_POST_REJECTED_STATE) {
        posts_reject_req reject = test_reject_req(number, 1, POSTS_ACTOR_PERSON, "declined");
        return test_fold_note(EDITORIAL_POST_REJECTED, &reject.fact, sizeof reject.fact, reject.note);
    }
    posts_withdraw_req withdraw = test_withdraw_req(number, 1, POSTS_ACTOR_PERSON, "pulled");
    return test_fold_note(EDITORIAL_POST_WITHDRAWN, &withdraw.fact, sizeof withdraw.fact, withdraw.note);
}

bool test_seed_state(uint32_t number, uint8_t target_state, int64_t time_us, uint64_t seq) {
    posts_draft_req draft = test_draft_req(number, 1, POSTS_ACTOR_SYSTEM, "Sample event announcement");
    posts_approve_req approve;
    posts_schedule_req schedule;
    if (!test_fold_draft(&draft, time_us, seq)) return false;
    if (target_state == EDITORIAL_POST_DRAFT) return true;
    if (target_state != EDITORIAL_POST_APPROVED_STATE && target_state != EDITORIAL_POST_SCHEDULED_STATE) {
        return seed_closed_state(number, target_state, seq);
    }
    approve = test_approve_req(number, 1, 7, 0);
    if (!test_fold_fixed(EDITORIAL_POST_APPROVED, &approve.fact, sizeof approve.fact, seq + 1)) return false;
    if (target_state == EDITORIAL_POST_APPROVED_STATE) return true;
    schedule = test_schedule_req(number, 1, POSTS_ACTOR_SYSTEM, 1800001000);
    return test_fold_fixed(EDITORIAL_POST_SCHEDULED, &schedule.fact, sizeof schedule.fact, seq + 2);
}

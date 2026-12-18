#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_media/src/cases_media_glue.h"

enum { MICROSECONDS = 1000 };

static bool lasted(int64_t from_us, int64_t now_us, uint32_t most_ms) {
    return now_us >= from_us && ((uint64_t)now_us - (uint64_t)from_us) / MICROSECONDS >= most_ms;
}

bool cases_media_upload_ended(const cases_media_upload *open, int64_t now_us) {
    return open->upload == 0u || lasted(open->opened_us, now_us, CASES_MEDIA_UPLOAD_MS);
}

static bool permit_ended(const cases_media_permit *permit, int64_t now_us) {
    return permit->person == 0u || lasted(permit->from_us, now_us, CASES_MEDIA_PERMIT_MS);
}

static cases_media_upload *upload_place(cases_media_desk *state, int64_t now_us) {
    cases_media_upload *ended = NULL;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        if (state->uploads[index].upload == 0u) return &state->uploads[index];
        if (ended == NULL && cases_media_upload_ended(&state->uploads[index], now_us)) ended = &state->uploads[index];
    }
    return ended;
}

static cases_media_permit *permit_place(cases_media_desk *state, int64_t now_us) {
    cases_media_permit *ended = NULL;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        if (state->permits[index].person == 0u) return &state->permits[index];
        if (ended == NULL && permit_ended(&state->permits[index], now_us)) ended = &state->permits[index];
    }
    return ended;
}

static bool open_holds(const cases_media_upload *open) {
    if (open->upload == 0u || open->owner == 0u || open->person == 0u) return false;
    return open->parts != 0u && open->parts <= CASES_MEDIA_PARTS;
}

static void end_upload(cases_media_desk *state, uint32_t upload, uint32_t person) {
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        cases_media_upload *open = &state->uploads[index];
        if (upload != 0u && open->upload == upload && open->person == person) *open = (cases_media_upload){0};
    }
}

static void count_dropped(cases_media_desk *state) {
    if (state->dropped < UINT32_MAX) state->dropped++;
}

void cases_media_desk_on_started(cases_media_desk *state, const ev_head *head, const ev_started *event) {
    (void)head;
    memset(state->uploads, 0, sizeof state->uploads);
    memset(state->permits, 0, sizeof state->permits);
    state->starts = event->starts;
}

static void add_upload(cases_media_desk *state, const cases_media_upload *open) {
    cases_media_upload *place = upload_place(state, open->opened_us);
    if (place == NULL || !open_holds(open) || cases_media_upload_of(state, open->upload) != NULL) {
        count_dropped(state);
        return;
    }
    *place = *open;
}

void cases_media_desk_on_upload_opened(cases_media_desk *state, const ev_head *head, const cases_upload_opened *event) {
    cases_media_upload open = {.opened_us = head->time_us, .bytes = event->bytes, .upload = event->upload,
                               .owner = event->owner, .person = event->person, .owner_kind = event->owner_kind,
                               .scope = event->scope, .kind = event->kind, .parts = event->parts};
    add_upload(state, &open);
}

void cases_media_desk_on_article_upload(cases_media_desk *state, const ev_head *head, const cases_article_upload *event) {
    cases_media_upload open = {.opened_us = head->time_us, .bytes = event->bytes, .upload = event->upload,
                               .owner = event->article, .person = event->person, .owner_kind = CASES_OWNER_ARTICLE,
                               .scope = CASES_SCOPE_OWNERS, .kind = event->kind, .parts = event->parts};
    add_upload(state, &open);
}

void cases_media_desk_on_media_set(cases_media_desk *state, const ev_head *head, const cases_media_set *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    end_upload(state, event->media, event->editor);
}

static void add_permit(cases_media_desk *state, const ev_head *head, const cases_media_seen *event) {
    cases_media_permit *place = permit_place(state, head->time_us);
    if (place == NULL) {
        count_dropped(state);
        return;
    }
    *place = (cases_media_permit){.conn = event->conn, .from_us = head->time_us, .person = event->person,
                                  .media = event->media, .act = event->act};
}

void cases_media_desk_on_media_seen(cases_media_desk *state, const ev_head *head, const cases_media_seen *event) {
    bool allowed = event->why == CASES_WHY_ALLOWED;
    if (event->act == CASES_MEDIA_STORE || (event->act == CASES_MEDIA_DONE && !allowed)) end_upload(state, event->media, event->person);
    if (event->act < CASES_MEDIA_GET || !allowed || event->person == 0u) return;
    add_permit(state, head, event);
}

void cases_media_desk_on_upload_sent(cases_media_desk *state, const ev_head *head, const upload_sent *event) {
    (void)head;
    if (event->starts != state->starts) return;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        cases_media_permit *permit = &state->permits[index];
        if (permit->person != 0u && permit->conn == event->conn) *permit = (cases_media_permit){0};
    }
}

void cases_media_desk_on_upload_revoked(cases_media_desk *state, const ev_head *head, const upload_revoked *event) {
    (void)head;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        cases_media_permit *permit = &state->permits[index];
        if (permit->person != 0u && permit->conn == event->conn) permit->cut = 1;
    }
}

const cases_media_upload *cases_media_upload_of(const cases_media_desk *desk, uint32_t upload) {
    if (upload == 0u) return NULL;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        if (desk->uploads[index].upload == upload) return &desk->uploads[index];
    }
    return NULL;
}

uint32_t cases_media_uploads_of(const cases_media_desk *desk, uint32_t person, int64_t now_us) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        const cases_media_upload *open = &desk->uploads[index];
        if (open->person == person && !cases_media_upload_ended(open, now_us)) count++;
    }
    return count;
}

uint32_t cases_media_uploads_left(const cases_media_desk *desk, int64_t now_us) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        count += cases_media_upload_ended(&desk->uploads[index], now_us) ? 1u : 0u;
    }
    return count;
}

uint32_t cases_media_parts_waiting(const cases_media_desk *desk, int64_t now_us) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        const cases_media_upload *open = &desk->uploads[index];
        count += cases_media_upload_ended(open, now_us) ? 0u : open->parts;
    }
    return count;
}

uint32_t cases_media_permits_left(const cases_media_desk *desk, int64_t now_us) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) count += permit_ended(&desk->permits[index], now_us) ? 1u : 0u;
    return count;
}

bool cases_media_permits_held(const cases_media_desk *desk) {
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        if (desk->permits[index].person != 0u) return true;
    }
    return false;
}

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_media/src/cases_media_glue.h"

static bool opened_holds(const cases_upload_opened *event) {
    if (event->upload == 0u || event->owner == 0u || event->person == 0u) return false;
    return event->parts != 0u && event->parts <= CASES_MEDIA_PARTS;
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

void cases_media_desk_on_upload_opened(cases_media_desk *state, const ev_head *head, const cases_upload_opened *event) {
    if (!opened_holds(event) || cases_media_upload_of(state, event->upload) != NULL) {
        count_dropped(state);
        return;
    }
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        if (state->uploads[index].upload != 0u) continue;
        state->uploads[index] = (cases_media_upload){.opened_us = head->time_us, .bytes = event->bytes, .upload = event->upload,
                                                     .owner = event->owner, .person = event->person,
                                                     .owner_kind = event->owner_kind, .scope = event->scope,
                                                     .kind = event->kind, .parts = event->parts};
        return;
    }
    count_dropped(state);
}

void cases_media_desk_on_media_set(cases_media_desk *state, const ev_head *head, const cases_media_set *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    end_upload(state, event->media, event->editor);
}

static void add_permit(cases_media_desk *state, const ev_head *head, const cases_media_seen *event) {
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        if (state->permits[index].person != 0u) continue;
        state->permits[index] = (cases_media_permit){.conn = event->conn, .from_us = head->time_us, .person = event->person,
                                                     .media = event->media, .act = event->act};
        return;
    }
    count_dropped(state);
}

void cases_media_desk_on_media_seen(cases_media_desk *state, const ev_head *head, const cases_media_seen *event) {
    bool allowed = event->why == CASES_WHY_ALLOWED;
    if (event->act == CASES_MEDIA_STORE || (event->act == CASES_MEDIA_DONE && !allowed)) end_upload(state, event->media, event->person);
    if (event->act == CASES_MEDIA_GET && allowed && event->person != 0u) add_permit(state, head, event);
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

uint32_t cases_media_uploads_of(const cases_media_desk *desk, uint32_t person) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        if (desk->uploads[index].upload != 0u && desk->uploads[index].person == person) count++;
    }
    return count;
}

uint32_t cases_media_uploads_left(const cases_media_desk *desk) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) count += desk->uploads[index].upload == 0u ? 1u : 0u;
    return count;
}

uint32_t cases_media_parts_waiting(const cases_media_desk *desk) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) count += desk->uploads[index].parts;
    return count;
}

uint32_t cases_media_permits_left(const cases_media_desk *desk) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) count += desk->permits[index].person == 0u ? 1u : 0u;
    return count;
}

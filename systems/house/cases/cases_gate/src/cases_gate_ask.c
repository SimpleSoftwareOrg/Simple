#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

enum { PARTS_MAX = CASES_GATE_VIDEO_MAX / UPLOAD_PART_BYTES };

static const cases_gate_verdict later = {.status = CASES_GATE_LATER, .why = CASES_WHY_FULL};

static uint8_t parts_of(uint64_t bytes) {
    uint64_t capped = bytes <= CASES_GATE_VIDEO_MAX ? bytes : CASES_GATE_VIDEO_MAX;
    return core_at_most_u8((capped + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES, PARTS_MAX);
}

static uint16_t open_status(const upload_asked *event) {
    if (event->scope != UPLOAD_SCOPE_CASE || event->case_id == 0u || event->bytes == 0u) return CASES_GATE_BAD;
    if (event->kind != UPLOAD_KIND_IMAGE && event->kind != UPLOAD_KIND_VIDEO) return CASES_GATE_BAD;
    if (event->bytes > (event->kind == UPLOAD_KIND_IMAGE ? CASES_GATE_IMAGE_MAX : CASES_GATE_VIDEO_MAX)) return CASES_GATE_TOO_LARGE;
    return CASES_GATE_OK;
}

static bool open_room(const cases_gate_run *run, uint8_t parts) {
    const cases_media_desk *desk = run->facts.desk;
    int64_t now_us = run->head->time_us;
    uint32_t waiting = CASES_MEDIA_UPLOADS - cases_media_uploads_left(desk, now_us);
    return cases_media_room(run->facts.media, waiting + 1u, cases_media_parts_waiting(desk, now_us) + parts);
}

static void about(cases_gate_run *run, uint32_t owner, uint8_t owner_kind) {
    run->seen.owner = owner;
    run->seen.owner_kind = owner_kind;
}

static cases_gate_verdict open_verdict(const cases_gate_run *run, const upload_asked *event) {
    cases_gate_verdict verdict = {.status = open_status(event), .why = CASES_WHY_INVALID};
    if (verdict.status != CASES_GATE_OK) return verdict;
    verdict = (cases_gate_verdict){CASES_GATE_NONE, cases_gate_case_why(run, event->case_id, HOUSE_CASE_MEDIA_ATTACH)};
    if (verdict.why != CASES_WHY_ALLOWED) return verdict;
    if (!open_room(run, parts_of(event->bytes))) return (cases_gate_verdict){CASES_GATE_NO_ROOM, CASES_WHY_FULL};
    if (cases_media_uploads_left(run->facts.desk, run->head->time_us) == 0u) return later;
    if (cases_media_uploads_of(run->facts.desk, run->caller.person, run->head->time_us) >= CASES_MEDIA_PERSON_UPLOADS) return later;
    return verdict;
}

void cases_gate_open(cases_gate_run *run, const upload_asked *event) {
    cases_upload_opened opened = {.conn = event->conn, .bytes = event->bytes, .owner = event->case_id, .person = run->caller.person,
                                  .owner_kind = CASES_OWNER_CASE, .scope = CASES_SCOPE_CASE, .kind = event->kind,
                                  .parts = parts_of(event->bytes)};
    cases_gate_verdict verdict = open_verdict(run, event);
    about(run, event->case_id, event->case_id != 0u ? CASES_OWNER_CASE : 0u);
    if (verdict.why != CASES_WHY_ALLOWED) {
        cases_gate_finish(run, verdict);
        return;
    }
    opened.upload = cases_media_new_number(run->facts.media, run->facts.desk, run->facts.book->seed ^ run->head->seq);
    run->answer.bytes = event->bytes;
    run->answer.upload = opened.upload;
    run->answer.parts = opened.parts;
    run->answer.status = CASES_GATE_OK;
    if (opened.upload == 0u || !cases_gate_emit_upload_opened(run->out, &opened)) return;
    cases_gate_emit_upload_answer(run->out, &run->answer);
}

static uint8_t done_why(const cases_gate_run *run, const cases_media_upload *open) {
    if (open == NULL) return CASES_WHY_NO_FILE;
    if (open->person != run->caller.person) return CASES_WHY_NO_ACCESS;
    return cases_media_upload_ended(open, run->head->time_us) ? CASES_WHY_NO_FILE : cases_gate_case_why(run, open->owner, HOUSE_CASE_MEDIA_ATTACH);
}

void cases_gate_done(cases_gate_run *run, const upload_asked *event) {
    const cases_media_upload *open = cases_media_upload_of(run->facts.desk, event->number);
    cases_gate_verdict verdict = {CASES_GATE_NONE, done_why(run, open)};
    if (open != NULL) about(run, open->owner, open->owner_kind);
    if (verdict.why != CASES_WHY_ALLOWED) {
        cases_gate_finish(run, verdict);
        return;
    }
    run->answer.upload = open->upload;
    run->answer.status = CASES_GATE_GO_ON;
    cases_gate_emit_upload_answer(run->out, &run->answer);
}

static void serve(cases_gate_run *run, const cases_media_item *item, const cases_media_part *parts) {
    upload_serve event = {.starts = run->answer.starts, .conn = run->answer.conn, .bytes = item->bytes, .media = item->media,
                          .type = item->type, .store = UPLOAD_STORE_MEDIA, .parts = item->parts};
    uint32_t bytes = (uint32_t)item->parts * CASES_HASH_BYTES;
    unsigned char *tail = NULL;
    run->seen.why = CASES_WHY_ALLOWED;
    cases_gate_emit_media_seen(run->out, &run->seen);
    tail = cases_gate_emit_upload_serve(run->out, &event, bytes);
    if (tail == NULL) return;
    memcpy(tail, parts, bytes);
    ev_commit(run->out);
}

void cases_gate_get(cases_gate_run *run, const upload_asked *event) {
    const cases_media_item *item = cases_media_find(run->facts.media, event->number);
    const cases_media_part *parts = item == NULL ? NULL : cases_media_parts(run->facts.media, item);
    cases_gate_verdict verdict = {CASES_GATE_NONE, cases_gate_file_why(run, run->seen.act, item)};
    if (item != NULL) about(run, item->owner, item->owner_kind);
    if (verdict.why == CASES_WHY_ALLOWED && cases_media_permits_left(run->facts.desk, run->head->time_us) == 0u) verdict = later;
    if (verdict.why == CASES_WHY_ALLOWED && parts != NULL) {
        serve(run, item, parts);
        return;
    }
    if (parts == NULL && item != NULL) verdict = (cases_gate_verdict){CASES_GATE_NONE, CASES_WHY_NO_FILE};
    cases_gate_finish(run, verdict);
}

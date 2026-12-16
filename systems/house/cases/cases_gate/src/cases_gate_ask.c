#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

static const cases_gate_verdict later = {.status = CASES_GATE_LATER, .why = CASES_WHY_FULL};

static uint8_t parts_of(uint64_t bytes) {
    return ((bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES) & UINT8_MAX;
}

static uint16_t open_status(const cases_gate_wish *wish) {
    if (!wish->fits || wish->owner == 0u || wish->bytes == 0u) return CASES_GATE_BAD;
    if (wish->kind != UPLOAD_KIND_IMAGE && wish->kind != UPLOAD_KIND_VIDEO) return CASES_GATE_BAD;
    if (wish->bytes > (wish->kind == UPLOAD_KIND_IMAGE ? CASES_GATE_IMAGE_MAX : CASES_GATE_VIDEO_MAX)) return CASES_GATE_TOO_LARGE;
    return CASES_GATE_OK;
}

static bool owner_room(const cases_gate_run *run, const cases_gate_wish *wish) {
    if (wish->owner_kind != CASES_OWNER_ARTICLE) return true;
    return cases_media_article_room(run->facts.media, run->facts.desk, wish->owner, run->head->time_us);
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

static cases_gate_verdict open_verdict(const cases_gate_run *run, const cases_gate_wish *wish) {
    cases_gate_verdict verdict = {.status = open_status(wish), .why = CASES_WHY_INVALID};
    if (verdict.status != CASES_GATE_OK) return verdict;
    verdict = (cases_gate_verdict){CASES_GATE_NONE, cases_gate_add_why(run, wish->owner_kind, wish->owner)};
    if (verdict.why != CASES_WHY_ALLOWED) return verdict;
    if (!open_room(run, parts_of(wish->bytes)) || !owner_room(run, wish)) return (cases_gate_verdict){CASES_GATE_NO_ROOM, CASES_WHY_FULL};
    if (cases_media_uploads_left(run->facts.desk, run->head->time_us) == 0u) return later;
    if (cases_media_uploads_of(run->facts.desk, run->caller.person, run->head->time_us) >= CASES_MEDIA_PERSON_UPLOADS) return later;
    return verdict;
}

static uint32_t opened(cases_gate_run *run, const cases_gate_wish *wish) {
    cases_gate_verdict verdict = open_verdict(run, wish);
    about(run, wish->owner, wish->owner != 0u ? wish->owner_kind : 0u);
    if (verdict.why != CASES_WHY_ALLOWED) {
        cases_gate_finish(run, verdict);
        return 0;
    }
    run->answer.upload = cases_media_new_number(run->facts.media, run->facts.desk, run->facts.book->seed ^ run->head->seq);
    run->answer.bytes = wish->bytes;
    run->answer.parts = parts_of(wish->bytes);
    run->answer.status = CASES_GATE_OK;
    return run->answer.upload;
}

void cases_gate_open(cases_gate_run *run, const upload_asked *event) {
    cases_gate_wish wish = {.bytes = event->bytes, .owner = event->case_id, .owner_kind = CASES_OWNER_CASE, .kind = event->kind,
                            .fits = event->scope == UPLOAD_SCOPE_CASE};
    cases_upload_opened record = {.conn = event->conn, .bytes = event->bytes, .owner = event->case_id, .person = run->caller.person,
                                  .owner_kind = CASES_OWNER_CASE, .scope = CASES_SCOPE_CASE, .kind = event->kind,
                                  .parts = parts_of(event->bytes)};
    record.upload = opened(run, &wish);
    if (record.upload == 0u || !cases_gate_emit_upload_opened(run->out, &record)) return;
    (void)cases_gate_emit_upload_answer(run->out, &run->answer);
}

void cases_gate_open_article(cases_gate_run *run, const upload_article_asked *event) {
    cases_gate_wish wish = {.bytes = event->bytes, .owner = event->article, .owner_kind = CASES_OWNER_ARTICLE, .kind = event->kind,
                            .fits = true};
    cases_article_upload record = {.conn = event->conn, .bytes = event->bytes, .article = event->article,
                                   .person = run->caller.person, .kind = event->kind, .parts = parts_of(event->bytes)};
    record.upload = opened(run, &wish);
    if (record.upload == 0u || !cases_gate_emit_article_upload(run->out, &record)) return;
    (void)cases_gate_emit_upload_answer(run->out, &run->answer);
}

static uint8_t done_why(const cases_gate_run *run, const cases_media_upload *open) {
    if (open == NULL) return CASES_WHY_NO_FILE;
    if (open->person != run->caller.person) return CASES_WHY_NO_ACCESS;
    return cases_media_upload_ended(open, run->head->time_us) ? CASES_WHY_NO_FILE : cases_gate_add_why(run, open->owner_kind, open->owner);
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
    (void)cases_gate_emit_upload_answer(run->out, &run->answer);
}

static void serve(cases_gate_run *run, const cases_media_item *item, const cases_media_part *parts) {
    upload_serve event = {.starts = run->answer.starts, .conn = run->answer.conn, .bytes = item->bytes, .media = item->media,
                          .type = item->type, .store = UPLOAD_STORE_MEDIA, .parts = item->parts};
    uint32_t bytes = (uint32_t)item->parts * CASES_HASH_BYTES;
    unsigned char *tail = NULL;
    run->seen.why = CASES_WHY_ALLOWED;
    if (!cases_gate_emit_media_seen(run->out, &run->seen)) return;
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

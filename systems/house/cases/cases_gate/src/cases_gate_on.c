#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

static const uint8_t acts[UPLOAD_ASK_ORIGINAL + 1] = {
    [UPLOAD_ASK_OPEN] = CASES_MEDIA_OPEN, [UPLOAD_ASK_DONE] = CASES_MEDIA_DONE,
    [UPLOAD_ASK_GET] = CASES_MEDIA_GET, [UPLOAD_ASK_EXPORT] = CASES_MEDIA_EXPORT,
    [UPLOAD_ASK_ORIGINAL] = CASES_MEDIA_ORIGINAL};

static uint8_t find_caller(cases_gate_run *run, const ev_view *view, uint16_t email_bytes) {
    uint32_t tail_bytes = 0;
    uint32_t person = 0;
    uint32_t matches = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != email_bytes) return CASES_WHY_INVALID;
    matches = house_roles_by_email(run->facts.roles, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &person);
    cases_gate_as(run, person);
    run->seen.person = person;
    if (matches == 0u) return CASES_WHY_NO_PERSON;
    return matches == 1u ? CASES_WHY_ALLOWED : CASES_WHY_TWO_PEOPLE;
}

static void answer(cases_gate_run *run, const upload_asked *event) {
    switch (event->route) {
    case UPLOAD_ASK_OPEN: cases_gate_open(run, event); break;
    case UPLOAD_ASK_DONE: cases_gate_done(run, event); break;
    case UPLOAD_ASK_GET:
    case UPLOAD_ASK_ORIGINAL: cases_gate_get(run, event); break;
    default: cases_gate_finish(run, (cases_gate_verdict){CASES_GATE_NONE, CASES_WHY_NO_FILE}); break;
    }
}

void cases_gate_on_upload_asked(const ev_view *view, const ev_head *head, const upload_asked *event, ev_out *out) {
    cases_gate_run run = {.head = head, .out = out, .answer = {.starts = event->starts, .conn = event->conn},
                          .seen = {.conn = event->conn, .media = event->number}};
    cases_gate_verdict verdict = {CASES_GATE_NONE, CASES_WHY_NO_FILE};
    if (event->route > UPLOAD_ASK_ORIGINAL || acts[event->route] == 0u || !cases_gate_start(&run, view)) return;
    if (event->starts != run.facts.desk->starts) return;
    run.seen.act = acts[event->route];
    verdict.why = find_caller(&run, view, event->email_bytes);
    if (verdict.why == CASES_WHY_ALLOWED) {
        answer(&run, event);
    } else {
        cases_gate_finish(&run, verdict);
    }
}

void cases_gate_on_upload_article_asked(const ev_view *view, const ev_head *head, const upload_article_asked *event, ev_out *out) {
    cases_gate_run run = {.head = head, .out = out, .answer = {.starts = event->starts, .conn = event->conn},
                          .seen = {.conn = event->conn, .act = CASES_MEDIA_OPEN}};
    cases_gate_verdict verdict = {CASES_GATE_NONE, CASES_WHY_NO_FILE};
    if (!cases_gate_start(&run, view) || event->starts != run.facts.desk->starts) return;
    verdict.why = find_caller(&run, view, event->email_bytes);
    if (verdict.why == CASES_WHY_ALLOWED) {
        cases_gate_open_article(&run, event);
    } else {
        cases_gate_finish(&run, verdict);
    }
}

static const uint16_t put_statuses[UPLOAD_PUT_CUT + 1] = {
    [UPLOAD_PUT_OK] = CASES_GATE_OK,           [UPLOAD_PUT_INCOMPLETE] = CASES_GATE_CONFLICT,
    [UPLOAD_PUT_REFUSED] = CASES_GATE_CONFLICT, [UPLOAD_PUT_FULL] = CASES_GATE_NO_ROOM,
    [UPLOAD_PUT_NO_ROOM] = CASES_GATE_NO_ROOM, [UPLOAD_PUT_DISK] = CASES_GATE_FAILED,
    [UPLOAD_PUT_BUSY] = CASES_GATE_LATER,      [UPLOAD_PUT_CUT] = CASES_GATE_CONFLICT};

static bool kind_fits(uint8_t kind, uint8_t type) {
    bool image = type == UPLOAD_TYPE_JPEG || type == UPLOAD_TYPE_PNG || type == UPLOAD_TYPE_WEBP;
    bool video = type == UPLOAD_TYPE_MP4 || type == UPLOAD_TYPE_WEBM || type == UPLOAD_TYPE_QUICKTIME;
    return kind == UPLOAD_KIND_IMAGE ? image : video;
}

static cases_gate_verdict stored_verdict(const cases_gate_run *run, const cases_media_upload *open, const upload_finished *event) {
    if (cases_media_upload_ended(open, run->head->time_us)) return (cases_gate_verdict){CASES_GATE_NONE, CASES_WHY_NO_FILE};
    if (event->outcome > UPLOAD_PUT_CUT) return (cases_gate_verdict){CASES_GATE_FAILED, CASES_WHY_FAILED};
    if (event->outcome != UPLOAD_PUT_OK) return (cases_gate_verdict){put_statuses[event->outcome], CASES_WHY_FAILED};
    if (event->bytes != open->bytes || event->parts != open->parts) return (cases_gate_verdict){CASES_GATE_CONFLICT, CASES_WHY_INVALID};
    if (!kind_fits(open->kind, event->type)) return (cases_gate_verdict){CASES_GATE_TYPE, CASES_WHY_INVALID};
    return (cases_gate_verdict){CASES_GATE_NONE, cases_gate_add_why(run, open->owner_kind, open->owner)};
}

static void refuse(cases_gate_run *run, cases_gate_verdict verdict) {
    upload_sweep sweep = {.starts = run->answer.starts};
    cases_gate_finish(run, verdict);
    (void)cases_gate_emit_upload_sweep(run->out, &sweep);
}

static void record(cases_gate_run *run, const ev_view *view, const cases_media_upload *open, const upload_finished *event) {
    cases_media_set item = {.bytes = event->bytes, .media = open->upload, .owner = open->owner, .editor = open->person,
                            .owner_kind = open->owner_kind, .scope = open->scope, .type = event->type, .parts = event->parts};
    uint32_t bytes = 0;
    const unsigned char *hashes = ev_view_tail(view, &bytes);
    unsigned char *tail = NULL;
    if (hashes == NULL || bytes != (uint32_t)event->parts * CASES_HASH_BYTES) {
        refuse(run, (cases_gate_verdict){CASES_GATE_FAILED, CASES_WHY_FAILED});
        return;
    }
    memcpy(item.hash, event->hash, sizeof item.hash);
    tail = cases_gate_emit_media_set(run->out, &item, bytes);
    if (tail == NULL) return;
    memcpy(tail, hashes, bytes);
    ev_commit(run->out);
    run->answer.media = item.media;
    cases_gate_finish(run, (cases_gate_verdict){CASES_GATE_OK, CASES_WHY_ALLOWED});
}

void cases_gate_on_upload_finished(const ev_view *view, const ev_head *head, const upload_finished *event, ev_out *out) {
    cases_gate_run run = {.head = head, .out = out, .answer = {.starts = event->starts, .conn = event->conn, .upload = event->upload},
                          .seen = {.conn = event->conn, .media = event->upload, .act = CASES_MEDIA_STORE}};
    cases_gate_verdict verdict = {CASES_GATE_NONE, CASES_WHY_NO_FILE};
    const cases_media_upload *open = NULL;
    if (!cases_gate_start(&run, view) || event->starts != run.facts.desk->starts) return;
    open = cases_media_upload_of(run.facts.desk, event->upload);
    if (open != NULL) {
        cases_gate_as(&run, open->person);
        run.seen.person = open->person;
        run.seen.owner = open->owner;
        run.seen.owner_kind = open->owner_kind;
        verdict = stored_verdict(&run, open, event);
    }
    if (verdict.why == CASES_WHY_ALLOWED) {
        record(&run, view, open, event);
        return;
    }
    refuse(&run, verdict);
}

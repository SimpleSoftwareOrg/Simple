#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

static void serve(cases_gate_run *run, const cases_export_row *row) {
    upload_serve event = {.starts = run->answer.starts, .conn = run->answer.conn, .bytes = row->bytes, .media = row->case_id,
                          .type = UPLOAD_TYPE_MARKDOWN, .store = UPLOAD_STORE_EXPORTS, .parts = 1};
    unsigned char *tail = NULL;
    run->seen.why = CASES_WHY_ALLOWED;
    if (!cases_gate_emit_media_seen(run->out, &run->seen)) return;
    tail = cases_gate_emit_upload_serve(run->out, &event, CASES_HASH_BYTES);
    if (tail == NULL) return;
    memcpy(tail, row->hash, CASES_HASH_BYTES);
    ev_commit(run->out);
}

void cases_gate_export(cases_gate_run *run, const upload_asked *event) {
    const cases_export_row *row = cases_export_of_case(run->facts.exports, event->number);
    cases_gate_verdict verdict = {CASES_GATE_NONE, cases_gate_case_why(run, event->number, HOUSE_CASE_EXPORT)};
    run->seen.media = 0;
    run->seen.owner = event->number;
    run->seen.owner_kind = CASES_OWNER_CASE;
    if (verdict.why != CASES_WHY_ALLOWED) {
        cases_gate_finish(run, verdict);
    } else if (!cases_export_ready(row, run->head->time_us)) {
        cases_gate_finish(run, (cases_gate_verdict){CASES_GATE_CONFLICT, CASES_WHY_NO_FILE});
    } else if (cases_media_permits_left(run->facts.desk, run->head->time_us) == 0u) {
        cases_gate_finish(run, (cases_gate_verdict){CASES_GATE_LATER, CASES_WHY_FULL});
    } else {
        serve(run, row);
    }
}

void cases_gate_on_export_drop(const ev_view *view, const ev_head *head, const export_drop *event, ev_out *out) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    const cases_export_book *exports = cases_gate_read_exports(view);
    const cases_export_row *row = NULL;
    (void)head;
    if (desk == NULL || exports == NULL) return;
    row = cases_export_of_hash(exports, event->hash);
    if (row == NULL) return;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        const cases_media_permit *permit = &desk->permits[index];
        upload_revoked revoked = {.starts = desk->starts, .conn = permit->conn};
        if (permit->person == 0u || permit->cut != 0u || permit->act != CASES_MEDIA_EXPORT || permit->media != row->case_id) continue;
        (void)cases_gate_emit_upload_revoked(out, &revoked);
    }
}

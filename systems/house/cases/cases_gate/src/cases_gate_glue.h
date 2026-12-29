#ifndef SYSTEMS_HOUSE_CASES_CASES_GATE_SRC_CASES_GATE_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_GATE_SRC_CASES_GATE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_gate/cases_gate.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum {
    CASES_GATE_OK = 200,
    CASES_GATE_GO_ON = 202,
    CASES_GATE_BAD = 400,
    CASES_GATE_NONE = 404,
    CASES_GATE_CONFLICT = 409,
    CASES_GATE_TOO_LARGE = 413,
    CASES_GATE_TYPE = 415,
    CASES_GATE_FAILED = 500,
    CASES_GATE_LATER = 503,
    CASES_GATE_NO_ROOM = 507
};

enum { CASES_GATE_SET_BYTES = 56 };

_Static_assert(sizeof(cases_media_set) == CASES_GATE_SET_BYTES, "cases.media_set is 56 bytes");

typedef struct cases_gate_facts {
    const house_roles_book *roles;
    const cases_book *book;
    const cases_media_book *media;
    const cases_media_desk *desk;
} cases_gate_facts;

typedef struct cases_gate_run {
    const ev_head *head;
    ev_out *out;
    cases_gate_facts facts;
    house_caller caller;
    int32_t today;
    cases_media_seen seen;
    upload_answer answer;
} cases_gate_run;

typedef struct cases_gate_verdict {
    uint16_t status;
    uint8_t why;
} cases_gate_verdict;

__attribute__((warn_unused_result)) const house_roles_book *cases_gate_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const cases_book *cases_gate_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const cases_media_book *cases_gate_read_media(const ev_view *view);
__attribute__((warn_unused_result)) const cases_media_desk *cases_gate_read_desk(const ev_view *view);

__attribute__((warn_unused_result)) bool cases_gate_emit_media_seen(ev_out *out, const cases_media_seen *event);
__attribute__((warn_unused_result)) bool cases_gate_emit_upload_opened(ev_out *out, const cases_upload_opened *event);
__attribute__((warn_unused_result)) bool cases_gate_emit_upload_answer(ev_out *out, const upload_answer *event);
__attribute__((warn_unused_result)) bool cases_gate_emit_rights_changed(ev_out *out, const cases_rights_changed *event);
__attribute__((warn_unused_result)) bool cases_gate_emit_upload_revoked(ev_out *out, const upload_revoked *event);
__attribute__((warn_unused_result)) bool cases_gate_emit_upload_sweep(ev_out *out, const upload_sweep *event);
__attribute__((warn_unused_result)) unsigned char *cases_gate_emit_media_set(ev_out *out, const cases_media_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_gate_emit_upload_serve(ev_out *out, const upload_serve *event, uint32_t tail_bytes);

void cases_gate_on_upload_asked(const ev_view *view, const ev_head *head, const upload_asked *event, ev_out *out);
void cases_gate_on_upload_finished(const ev_view *view, const ev_head *head, const upload_finished *event, ev_out *out);
void cases_gate_on_access_set(const ev_view *view, const ev_head *head, const cases_access_set *event, ev_out *out);
void cases_gate_on_erased(const ev_view *view, const ev_head *head, const cases_erased *event, ev_out *out);
void cases_gate_on_email_set(const ev_view *view, const ev_head *head, const people_email_set *event, ev_out *out);
void cases_gate_on_removed(const ev_view *view, const ev_head *head, const people_removed *event, ev_out *out);
void cases_gate_on_owners_seeded(const ev_view *view, const ev_head *head, const people_owners_seeded *event, ev_out *out);
void cases_gate_on_rights_changed(const ev_view *view, const ev_head *head, const cases_rights_changed *event, ev_out *out);

__attribute__((warn_unused_result)) bool cases_gate_start(cases_gate_run *run, const ev_view *view);
void cases_gate_as(cases_gate_run *run, uint32_t person);
void cases_gate_finish(cases_gate_run *run, cases_gate_verdict verdict);
__attribute__((warn_unused_result)) uint8_t cases_gate_case_why(const cases_gate_run *run, uint32_t case_id, uint8_t action);
__attribute__((warn_unused_result)) uint8_t cases_gate_item_why(const cases_gate_run *run, const cases_media_item *item);
__attribute__((warn_unused_result)) uint8_t cases_gate_file_why(const cases_gate_run *run, uint8_t act, const cases_media_item *item);
void cases_gate_open(cases_gate_run *run, const upload_asked *event);
void cases_gate_done(cases_gate_run *run, const upload_asked *event);
void cases_gate_get(cases_gate_run *run, const upload_asked *event);

#endif

#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_SRC_CASES_EXPORT_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_SRC_CASES_EXPORT_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_export/cases_export.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { CASES_EXPORT_ROOM = 0, CASES_EXPORT_BUSY = 1, CASES_EXPORT_NO_PLACE = 2 };

typedef struct cases_export_facts {
    const house_roles_book *roles;
    const cases_book *book;
    const cases_export_book *exports;
} cases_export_facts;

const house_roles_book *cases_export_read_roles(const ev_view *view);
const cases_book *cases_export_read_book(const ev_view *view);
const cases_export_book *cases_export_read_exports(const ev_view *view);

bool cases_export_emit_write(ev_out *out, const export_write *event);
bool cases_export_emit_drop(ev_out *out, const export_drop *event);
bool cases_export_emit_exported(ev_out *out, const cases_exported *event);
bool cases_export_emit_viewed(ev_out *out, const cases_viewed *event);
unsigned char *cases_export_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void cases_export_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void cases_export_on_written(const ev_view *view, const ev_head *head, const export_written *event, ev_out *out);
void cases_export_on_rights_changed(const ev_view *view, const ev_head *head, const cases_rights_changed *event, ev_out *out);
void cases_export_on_erased(const ev_view *view, const ev_head *head, const cases_erased *event, ev_out *out);
void cases_export_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void cases_export_book_on_started(cases_export_book *state, const ev_head *head, const ev_started *event);
void cases_export_book_on_write(cases_export_book *state, const ev_head *head, const export_write *event);
void cases_export_book_on_written(cases_export_book *state, const ev_head *head, const export_written *event);
void cases_export_book_on_drop(cases_export_book *state, const ev_head *head, const export_drop *event);
void cases_export_book_on_erased(cases_export_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail);

bool cases_export_waiting(const cases_export_row *row, int64_t now_us);
uint32_t cases_export_room(const cases_export_book *book, uint32_t case_id, int64_t now_us);
const cases_export_row *cases_export_of_stream(const cases_export_book *book, uint64_t stream);
house_caller cases_export_person(const house_roles_book *roles, uint32_t person);
bool cases_export_let_go(ev_out *out, uint64_t starts, const uint8_t hash[CASES_HASH_BYTES]);

#endif

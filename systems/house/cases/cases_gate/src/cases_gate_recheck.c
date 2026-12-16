#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

static void changed(const ev_view *view, ev_out *out, uint32_t case_id, uint32_t person) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    cases_rights_changed event = {.case_id = case_id, .person = person};
    if (desk == NULL || !cases_media_permits_held(desk)) return;
    (void)cases_gate_emit_rights_changed(out, &event);
}

static bool permit_refused(cases_gate_run *run, const cases_media_permit *permit) {
    if (permit->person == 0u || permit->cut != 0u) return false;
    cases_gate_as(run, permit->person);
    return cases_gate_file_why(run, permit->act, cases_media_find(run->facts.media, permit->media)) != CASES_WHY_ALLOWED;
}

static void cut_refused(const ev_view *view, const ev_head *head, ev_out *out) {
    cases_gate_run run = {.head = head, .out = out};
    const cases_media_desk *desk = NULL;
    if (!cases_gate_start(&run, view)) return;
    desk = run.facts.desk;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        upload_revoked revoked = {.starts = desk->starts, .conn = desk->permits[index].conn};
        if (permit_refused(&run, &desk->permits[index])) (void)cases_gate_emit_upload_revoked(out, &revoked);
    }
}

void cases_gate_on_rights_changed(const ev_view *view, const ev_head *head, const cases_rights_changed *event, ev_out *out) {
    (void)event;
    cut_refused(view, head, out);
}

void cases_gate_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    (void)event;
    cut_refused(view, head, out);
}

static bool article_in_view(const cases_media_desk *desk, const cases_media_book *book, uint32_t article) {
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        const cases_media_permit *permit = &desk->permits[index];
        const cases_media_item *item = permit->person == 0u || permit->cut != 0u ? NULL : cases_media_find(book, permit->media);
        if (item != NULL && cases_media_of_article(item, article)) return true;
    }
    return false;
}

void cases_gate_on_article_set(const ev_view *view, const ev_head *head, const knowhow_article_set *event, ev_out *out) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    const cases_media_book *book = cases_gate_read_media(view);
    clock_wake wake = {.after_s = 1};
    (void)head;
    if (desk == NULL || book == NULL || !article_in_view(desk, book, event->article)) return;
    (void)cases_gate_emit_clock_wake(out, &wake);
}

static bool case_has_files(const cases_media_book *book, uint32_t case_id) {
    for (uint32_t index = 0; index < book->count && index < CASES_MEDIA_ITEMS; index++) {
        if (book->items[index].owner_kind == CASES_OWNER_CASE && book->items[index].owner == case_id) return true;
    }
    return false;
}

void cases_gate_on_erased(const ev_view *view, const ev_head *head, const cases_erased *event, ev_out *out) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    const cases_media_book *book = cases_gate_read_media(view);
    upload_sweep sweep = {0};
    (void)head;
    if (event->target_kind != CASES_TARGET_CASE || desk == NULL || book == NULL) return;
    changed(view, out, event->target, 0);
    sweep.starts = desk->starts;
    if (case_has_files(book, event->target)) (void)cases_gate_emit_upload_sweep(out, &sweep);
}

void cases_gate_on_media_removed(const ev_view *view, const ev_head *head, const cases_media_removed *event, ev_out *out) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    const cases_media_book *book = cases_gate_read_media(view);
    const cases_media_item *item = book == NULL ? NULL : cases_media_find(book, event->media);
    upload_sweep sweep = {0};
    (void)head;
    if (desk == NULL || item == NULL || !cases_media_of_article(item, event->article)) return;
    changed(view, out, 0, 0);
    sweep.starts = desk->starts;
    (void)cases_gate_emit_upload_sweep(out, &sweep);
}

void cases_gate_on_access_set(const ev_view *view, const ev_head *head, const cases_access_set *event, ev_out *out) {
    (void)head;
    changed(view, out, event->case_id, event->person);
}

void cases_gate_on_email_set(const ev_view *view, const ev_head *head, const people_email_set *event, ev_out *out) {
    const cases_media_desk *desk = cases_gate_read_desk(view);
    (void)head;
    if (desk == NULL || event->person == 0u) return;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        upload_revoked revoked = {.starts = desk->starts, .conn = desk->permits[index].conn};
        if (desk->permits[index].person != event->person || desk->permits[index].cut != 0u) continue;
        (void)cases_gate_emit_upload_revoked(out, &revoked);
    }
}

void cases_gate_on_removed(const ev_view *view, const ev_head *head, const people_removed *event, ev_out *out) {
    (void)head;
    changed(view, out, 0, event->person);
}

void cases_gate_on_owners_seeded(const ev_view *view, const ev_head *head, const people_owners_seeded *event, ev_out *out) {
    (void)head;
    (void)event;
    changed(view, out, 0, 0);
}

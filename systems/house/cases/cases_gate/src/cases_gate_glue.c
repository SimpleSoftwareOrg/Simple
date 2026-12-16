#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"

static void cases_gate_thunk_upload_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_asked event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_upload_asked(view, head, &event, out);
}

static void cases_gate_thunk_upload_finished(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_finished event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_upload_finished(view, head, &event, out);
}

static void cases_gate_thunk_access_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_access_set event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_access_set(view, head, &event, out);
}

static void cases_gate_thunk_erased(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_erased(view, head, &event, out);
}

static void cases_gate_thunk_email_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_email_set(view, head, &event, out);
}

static void cases_gate_thunk_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_removed(view, head, &event, out);
}

static void cases_gate_thunk_owners_seeded(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_owners_seeded(view, head, &event, out);
}

static void cases_gate_thunk_rights_changed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_rights_changed event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_rights_changed(view, head, &event, out);
}

static void cases_gate_thunk_upload_article_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_article_asked event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_upload_article_asked(view, head, &event, out);
}

static void cases_gate_thunk_media_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_media_removed event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_media_removed(view, head, &event, out);
}

static void cases_gate_thunk_article_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    knowhow_article_set event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_article_set(view, head, &event, out);
}

static void cases_gate_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    cases_gate_on_tick(view, head, &event, out);
}

static const ev_entry *const cases_gate_slots[] = {&knowhow_article_set_entry};

static const ev_emit cases_gate_upload_asked_emits[] = {
    {.kind = CASES_UPLOAD_OPENED, .most = 1, .entry = &cases_upload_opened_entry},
    {.kind = CASES_MEDIA_SEEN, .most = 1, .entry = &cases_media_seen_entry},
    {.kind = CASES_UPLOAD_ANSWER, .most = 1, .entry = &upload_answer_entry},
    {.kind = CASES_UPLOAD_SERVE, .most = 1, .entry = &upload_serve_entry},
};

static const ev_emit cases_gate_upload_finished_emits[] = {
    {.kind = CASES_MEDIA_SET, .most = 1, .entry = &cases_media_set_entry},
    {.kind = CASES_MEDIA_SEEN, .most = 1, .entry = &cases_media_seen_entry},
    {.kind = CASES_UPLOAD_ANSWER, .most = 1, .entry = &upload_answer_entry},
    {.kind = CASES_UPLOAD_SWEEP, .most = 1, .entry = &upload_sweep_entry},
};

static const ev_emit cases_gate_access_set_emits[] = {
    {.kind = CASES_RIGHTS_CHANGED, .most = 1, .entry = &cases_rights_changed_entry},
};

static const ev_emit cases_gate_erased_emits[] = {
    {.kind = CASES_RIGHTS_CHANGED, .most = 1, .entry = &cases_rights_changed_entry},
    {.kind = CASES_UPLOAD_SWEEP, .most = 1, .entry = &upload_sweep_entry},
};

static const ev_emit cases_gate_email_set_emits[] = {
    {.kind = CASES_UPLOAD_REVOKED, .most = CASES_MEDIA_PERMITS, .entry = &upload_revoked_entry},
};

static const ev_emit cases_gate_removed_emits[] = {
    {.kind = CASES_RIGHTS_CHANGED, .most = 1, .entry = &cases_rights_changed_entry},
};

static const ev_emit cases_gate_owners_seeded_emits[] = {
    {.kind = CASES_RIGHTS_CHANGED, .most = 1, .entry = &cases_rights_changed_entry},
};

static const ev_emit cases_gate_rights_changed_emits[] = {
    {.kind = CASES_UPLOAD_REVOKED, .most = CASES_MEDIA_PERMITS, .entry = &upload_revoked_entry},
};

static const ev_emit cases_gate_upload_article_asked_emits[] = {
    {.kind = CASES_ARTICLE_UPLOAD, .most = 1, .entry = &cases_article_upload_entry},
    {.kind = CASES_MEDIA_SEEN, .most = 1, .entry = &cases_media_seen_entry},
    {.kind = CASES_UPLOAD_ANSWER, .most = 1, .entry = &upload_answer_entry},
};

static const ev_emit cases_gate_media_removed_emits[] = {
    {.kind = CASES_RIGHTS_CHANGED, .most = 1, .entry = &cases_rights_changed_entry},
    {.kind = CASES_UPLOAD_SWEEP, .most = 1, .entry = &upload_sweep_entry},
};

static const ev_emit cases_gate_article_set_emits[] = {
    {.kind = CASES_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit cases_gate_tick_emits[] = {
    {.kind = CASES_UPLOAD_REVOKED, .most = CASES_MEDIA_PERMITS, .entry = &upload_revoked_entry},
};

static const ev_handler cases_gate_handlers[] = {
    {.kind = CASES_UPLOAD_ASKED, .least = sizeof(upload_asked), .entry = &upload_asked_entry, .handle = cases_gate_thunk_upload_asked,
     .emits = cases_gate_upload_asked_emits,
     .emit_count = sizeof cases_gate_upload_asked_emits / sizeof cases_gate_upload_asked_emits[0]},
    {.kind = CASES_UPLOAD_FINISHED, .least = sizeof(upload_finished), .entry = &upload_finished_entry,
     .handle = cases_gate_thunk_upload_finished, .emits = cases_gate_upload_finished_emits,
     .emit_count = sizeof cases_gate_upload_finished_emits / sizeof cases_gate_upload_finished_emits[0]},
    {.kind = CASES_ACCESS_SET, .least = sizeof(cases_access_set), .entry = &cases_access_set_entry,
     .handle = cases_gate_thunk_access_set, .emits = cases_gate_access_set_emits,
     .emit_count = sizeof cases_gate_access_set_emits / sizeof cases_gate_access_set_emits[0]},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry,
     .handle = cases_gate_thunk_erased, .emits = cases_gate_erased_emits,
     .emit_count = sizeof cases_gate_erased_emits / sizeof cases_gate_erased_emits[0]},
    {.kind = HOUSE_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .handle = cases_gate_thunk_email_set, .emits = cases_gate_email_set_emits,
     .emit_count = sizeof cases_gate_email_set_emits / sizeof cases_gate_email_set_emits[0]},
    {.kind = HOUSE_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .handle = cases_gate_thunk_removed, .emits = cases_gate_removed_emits,
     .emit_count = sizeof cases_gate_removed_emits / sizeof cases_gate_removed_emits[0]},
    {.kind = HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded), .entry = &people_owners_seeded_entry,
     .handle = cases_gate_thunk_owners_seeded, .emits = cases_gate_owners_seeded_emits,
     .emit_count = sizeof cases_gate_owners_seeded_emits / sizeof cases_gate_owners_seeded_emits[0]},
    {.kind = CASES_RIGHTS_CHANGED, .least = sizeof(cases_rights_changed), .entry = &cases_rights_changed_entry,
     .handle = cases_gate_thunk_rights_changed, .emits = cases_gate_rights_changed_emits,
     .emit_count = sizeof cases_gate_rights_changed_emits / sizeof cases_gate_rights_changed_emits[0]},
    {.kind = CASES_UPLOAD_ARTICLE_ASKED, .least = sizeof(upload_article_asked), .entry = &upload_article_asked_entry,
     .handle = cases_gate_thunk_upload_article_asked, .emits = cases_gate_upload_article_asked_emits,
     .emit_count = sizeof cases_gate_upload_article_asked_emits / sizeof cases_gate_upload_article_asked_emits[0]},
    {.kind = CASES_MEDIA_REMOVED, .least = sizeof(cases_media_removed), .entry = &cases_media_removed_entry,
     .handle = cases_gate_thunk_media_removed, .emits = cases_gate_media_removed_emits,
     .emit_count = sizeof cases_gate_media_removed_emits / sizeof cases_gate_media_removed_emits[0]},
    {.kind = CASES_GATE_SLOT_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .handle = cases_gate_thunk_article_set, .emits = cases_gate_article_set_emits,
     .emit_count = sizeof cases_gate_article_set_emits / sizeof cases_gate_article_set_emits[0]},
    {.kind = CASES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = cases_gate_thunk_tick,
     .emits = cases_gate_tick_emits, .emit_count = sizeof cases_gate_tick_emits / sizeof cases_gate_tick_emits[0]},
};

static const ev_read cases_gate_reads[] = {
    {.selector = "house.roles", .bytes = sizeof(house_roles_book)},
    {.selector = "cases.book", .bytes = sizeof(cases_book)},
    {.selector = "cases.media", .bytes = sizeof(cases_media_book)},
    {.selector = "cases.desk", .bytes = sizeof(cases_media_desk)},
    {.selector = "house.articles", .bytes = sizeof(house_articles_book)},
};

const ev_module cases_gate_module = {
    .name = "cases.gate",
    .handlers = cases_gate_handlers,
    .handler_count = sizeof cases_gate_handlers / sizeof cases_gate_handlers[0],
    .reads = cases_gate_reads,
    .read_count = sizeof cases_gate_reads / sizeof cases_gate_reads[0],
    .slots = cases_gate_slots,
    .slot_count = sizeof cases_gate_slots / sizeof cases_gate_slots[0],
    .state_bytes = 0,
};

bool cases_gate_emit_media_seen(ev_out *out, const cases_media_seen *event) {
    unsigned char *payload = ev_reserve(out, CASES_MEDIA_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_upload_opened(ev_out *out, const cases_upload_opened *event) {
    unsigned char *payload = ev_reserve(out, CASES_UPLOAD_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_article_upload(ev_out *out, const cases_article_upload *event) {
    unsigned char *payload = ev_reserve(out, CASES_ARTICLE_UPLOAD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_upload_answer(ev_out *out, const upload_answer *event) {
    unsigned char *payload = ev_reserve(out, CASES_UPLOAD_ANSWER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_rights_changed(ev_out *out, const cases_rights_changed *event) {
    unsigned char *payload = ev_reserve(out, CASES_RIGHTS_CHANGED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_upload_revoked(ev_out *out, const upload_revoked *event) {
    unsigned char *payload = ev_reserve(out, CASES_UPLOAD_REVOKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_upload_sweep(ev_out *out, const upload_sweep *event) {
    unsigned char *payload = ev_reserve(out, CASES_UPLOAD_SWEEP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_gate_emit_clock_wake(ev_out *out, const clock_wake *event) {
    unsigned char *payload = ev_reserve(out, CASES_CLOCK_WAKE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *cases_gate_emit_media_set(ev_out *out, const cases_media_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_MEDIA_SET, CASES_GATE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_gate_emit_upload_serve(ev_out *out, const upload_serve *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_UPLOAD_SERVE, UPLOAD_SERVE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const house_roles_book *cases_gate_read_roles(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(house_roles_book));
}

const cases_book *cases_gate_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(cases_book));
}

const cases_media_book *cases_gate_read_media(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(cases_media_book));
}

const cases_media_desk *cases_gate_read_desk(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(cases_media_desk));
}

const house_articles_book *cases_gate_read_articles(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(house_articles_book));
}

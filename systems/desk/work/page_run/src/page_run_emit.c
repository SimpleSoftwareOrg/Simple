#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

bool page_run_emit_work_rejected(ev_out *out, const work_rejected *event) {
    unsigned char *payload = ev_reserve(out, WORK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_run_started(ev_out *out, const work_page_run_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_RUN_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_run_started(ev_out *out, const work_run_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_asked(ev_out *out, const work_page_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_moved(ev_out *out, const work_page_moved *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_MOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_stopped(ev_out *out, const work_page_stopped *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_STOPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_run_ended(ev_out *out, const work_run_ended *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_release_wanted(ev_out *out, const work_page_release_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_RELEASE_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_link_wanted(ev_out *out, const work_page_link_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_LINK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_guest_key_wanted(ev_out *out, const work_guest_key_wanted *event) {
    unsigned char *payload = ev_reserve(out, PAGE_RUN_SLOT_KEY_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_guest_click_wanted(ev_out *out, const work_guest_click_wanted *event) {
    unsigned char *payload = ev_reserve(out, PAGE_RUN_SLOT_CLICK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_yes_wanted(ev_out *out, const work_yes_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_YES_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"

static manual_ask_state manual_ask_audit_saved_own;
static manual_state manual_ask_audit_saved_manual;
static desk_setup_state manual_ask_audit_saved_owners;
static posting_content_state manual_ask_audit_saved_content;
static unsigned char manual_ask_audit_link_buf[sizeof(assist_manual_link_recorded) + ASSIST_URL_MAX];
static unsigned char manual_ask_audit_packet[CALL_REQUEST_BYTES + CALL_ARGS_MAX];

static bool manual_ask_audit_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool manual_ask_audit_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void manual_ask_audit_bench_load_state(manual_ask_state *own, manual_state *manual,
                                              desk_setup_state *owners, posting_content_state *content) {
    memcpy(own, manual_ask_bench_state(), sizeof *own);
    memcpy(manual, manual_ask_bench_manual(), sizeof *manual);
    memcpy(owners, manual_ask_bench_owners(), sizeof *owners);
    memcpy(content, manual_ask_bench_content(), sizeof *content);
}

void manual_ask_audit_mark_state(void) {
    manual_ask_audit_bench_load_state(&manual_ask_audit_saved_own, &manual_ask_audit_saved_manual,
                                      &manual_ask_audit_saved_owners, &manual_ask_audit_saved_content);
}

static bool manual_ask_audit_own_state_same(void) {
    const manual_ask_state *cur = manual_ask_bench_state();
    const manual_ask_state *saved = &manual_ask_audit_saved_own;
    if (memcmp(saved, cur, offsetof(manual_ask_state, audits)) != 0) return false;
    if (saved->editor_count != cur->editor_count) return false;
    if (saved->approver_count != cur->approver_count) return false;
    if (saved->unapplied != cur->unapplied) return false;
    return memcmp(saved->reserved, cur->reserved, sizeof saved->reserved) == 0;
}

bool manual_ask_audit_state_same(void) {
    if (!manual_ask_audit_own_state_same()) return false;
    if (memcmp(&manual_ask_audit_saved_manual, manual_ask_bench_manual(), sizeof manual_ask_audit_saved_manual) != 0) {
        return false;
    }
    if (memcmp(&manual_ask_audit_saved_owners, manual_ask_bench_owners(), sizeof manual_ask_audit_saved_owners) != 0) {
        return false;
    }
    return memcmp(&manual_ask_audit_saved_content, manual_ask_bench_content(),
                  sizeof manual_ask_audit_saved_content) == 0;
}

bool manual_ask_audit_open_owner(manual_ask_bench *bench) {
    if (!manual_ask_bench_open(bench)) return false;
    manual_ask_bench_seed_owner(MANUAL_ASK_BENCH_OWNER, "owner@venue-example.test");
    return true;
}

bool manual_ask_audit_open_editor(manual_ask_bench *bench) {
    if (!manual_ask_bench_open(bench)) return false;
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    return true;
}

bool manual_ask_audit_open_reader(manual_ask_bench *bench) {
    if (!manual_ask_bench_open(bench)) return false;
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_READER, 1u);
    return true;
}

bool manual_ask_audit_open_approver(manual_ask_bench *bench) {
    if (!manual_ask_bench_open(bench)) return false;
    manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, 1u);
    return true;
}

static bool manual_ask_audit_seed_person_added(uint32_t person, const char *email, size_t email_len) {
    static const char person_name[] = "owner";
    size_t name_len = sizeof person_name - 1u;
    uint16_t name_bytes = 0u;
    uint16_t email_bytes = 0u;
    uint32_t added_len = 0u;
    people_added added = {.person = person};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .time_us = 100};
    if (!manual_ask_audit_bench_u16(name_len, &name_bytes)) return false;
    if (!manual_ask_audit_bench_u16(email_len, &email_bytes)) return false;
    if (!manual_ask_audit_bench_u32(sizeof added + name_len + email_len, &added_len)) return false;
    added.name_bytes = name_bytes;
    added.email_bytes = email_bytes;
    memcpy(manual_ask_audit_link_buf, &added, sizeof added);
    memcpy(manual_ask_audit_link_buf + sizeof added, person_name, name_len);
    memcpy(manual_ask_audit_link_buf + sizeof added + name_len, email, email_len);
    head.len = added_len;
    return desk_setup_fold(manual_ask_bench_owners(), &head, manual_ask_audit_link_buf);
}

static bool manual_ask_audit_seed_person_email(uint32_t person, const char *email, size_t email_len) {
    uint16_t email_bytes = 0u;
    uint32_t head_len = 0u;
    people_email_set email_ev = {.person = person};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .time_us = 100};
    if (!manual_ask_audit_bench_u16(email_len, &email_bytes)) return false;
    if (!manual_ask_audit_bench_u32(sizeof email_ev + email_len, &head_len)) return false;
    email_ev.email_bytes = email_bytes;
    head.len = head_len;
    memcpy(manual_ask_audit_link_buf, &email_ev, sizeof email_ev);
    memcpy(manual_ask_audit_link_buf + sizeof email_ev, email, email_len);
    return desk_setup_fold(manual_ask_bench_owners(), &head, manual_ask_audit_link_buf);
}

bool manual_ask_audit_seed_person_only(uint32_t person, const char *email) {
    size_t email_len = strlen(email);
    if (!manual_ask_audit_seed_person_added(person, email, email_len)) return false;
    return manual_ask_audit_seed_person_email(person, email, email_len);
}

bool manual_ask_audit_seed_link(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t channel, const char *url) {
    size_t url_len = strlen(url);
    uint16_t url_bytes = 0u;
    uint32_t len = 0u;
    ev_head head;
    assist_manual_link_recorded link = {.recorded_utc = 5000, .person = MANUAL_ASK_BENCH_EDITOR, .channel = channel};
    if (url_len == 0u || url_len > ASSIST_URL_MAX) return false;
    if (!manual_ask_audit_bench_u16(url_len, &url_bytes)) return false;
    if (!manual_ask_audit_bench_u32(sizeof(assist_manual_link_recorded) + url_len, &len)) return false;
    link.url_bytes = url_bytes;
    memcpy(link.pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(manual_ask_audit_link_buf, &link, sizeof link);
    memcpy(manual_ask_audit_link_buf + sizeof link, url, url_len);
    head = (ev_head){.kind = ASSIST_MANUAL_LINK_RECORDED, .len = len, .time_us = 5000};
    return manual_fold(manual_ask_bench_manual(), &head, manual_ask_audit_link_buf);
}

bool manual_ask_audit_seed_closed(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t channel, uint8_t reason) {
    assist_manual_closed closed = {.closed_utc = 6000, .person = MANUAL_ASK_BENCH_EDITOR,
                                   .channel = channel, .reason = reason};
    ev_head head = {.kind = ASSIST_MANUAL_CLOSED, .len = sizeof closed, .time_us = 6000};
    memcpy(closed.pub_id, pub_id, ASSIST_ID_BYTES);
    return manual_fold(manual_ask_bench_manual(), &head, &closed);
}

evtest_rc manual_ask_audit_ask_stored(manual_ask_bench *bench, const call_request *req,
                                      const unsigned char *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    evtest_event event;
    uint32_t event_len = 0u;
    if (bench == NULL || req == NULL) return EVTEST_ARG;
    if (!manual_ask_audit_bench_u32(sizeof *req + safe, &event_len)) return EVTEST_ARG;
    memcpy(manual_ask_audit_packet, req, sizeof *req);
    if (safe > 0u && tail != NULL) memcpy(manual_ask_audit_packet + sizeof *req, tail, safe);
    event = (evtest_event){.kind = ASSIST_CALL_ASKED, .len = event_len, .payload = manual_ask_audit_packet,
                           .time_us = (int64_t)MANUAL_ASK_BENCH_START_UTC * 1000000, .stored = true};
    return evtest_kit_step(&bench->kit, &event);
}

uint32_t manual_ask_audit_output_total(const manual_ask_bench *bench) {
    return evtest_output_count(&bench->kit.bench);
}

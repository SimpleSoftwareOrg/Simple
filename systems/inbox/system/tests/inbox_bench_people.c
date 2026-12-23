#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"
#include "lib/view/rows/rows.h"

static _Alignas(8) unsigned char inbox_bench_people_buf[CALL_REQUEST_BYTES + 4096];

static bool inbox_bench_people_bytes_ok(size_t value, uint32_t limit, uint32_t *result) {
    if (value > limit || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_bench_people_u16(size_t value, uint16_t *result) {
    if (value > UINT16_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool inbox_bench_people_send(inbox_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    rawfile_origin origin = {.system = INBOX_BENCH_VENUE + 1U, .seq = bench->next_seq};
    inbox_bench_event wrapped = {.origin = &origin, .kind = kind, .payload = payload, .len = len};
    return inbox_bench_step_event(bench, &wrapped) == EVSTEP_DONE;
}

bool inbox_bench_seed_owner(inbox_bench *bench, const char *email) {
    size_t len = strlen(email);
    people_owners_seeded event = {.count = 1};
    uint32_t total = 0;
    uint8_t len_u8 = 0;
    if (len < 3 || len > 64) return false;
    memcpy(&len_u8, &len, 1U);
    event.email_1_bytes = len_u8;
    if (!inbox_bench_people_bytes_ok(sizeof event + len, sizeof inbox_bench_people_buf, &total)) return false;
    memcpy(inbox_bench_people_buf, &event, sizeof event);
    memcpy(inbox_bench_people_buf + sizeof event, email, len);
    return inbox_bench_people_send(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_bench_people_buf, total);
}

bool inbox_bench_seed_owners(inbox_bench *bench, const char *first, const char *second) {
    size_t first_len = strlen(first);
    size_t second_len = strlen(second);
    people_owners_seeded event = {.count = 2};
    uint32_t total = 0;
    if (first_len < 3 || first_len > 64 || second_len < 3 || second_len > 64) return false;
    memcpy(&event.email_1_bytes, &first_len, 1U);
    memcpy(&event.email_2_bytes, &second_len, 1U);
    if (!inbox_bench_people_bytes_ok(sizeof event + first_len + second_len, sizeof inbox_bench_people_buf, &total)) {
        return false;
    }
    memcpy(inbox_bench_people_buf, &event, sizeof event);
    memcpy(inbox_bench_people_buf + sizeof event, first, first_len);
    memcpy(inbox_bench_people_buf + sizeof event + first_len, second, second_len);
    return inbox_bench_people_send(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_bench_people_buf, total);
}

bool inbox_bench_add_person(inbox_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    people_added event;
    uint32_t total = 0;
    if (name_len > 64 || email_len > 64) return false;
    if (!inbox_bench_people_u16(name_len, &name_u16) || !inbox_bench_people_u16(email_len, &email_u16)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    if (!inbox_bench_people_bytes_ok(sizeof event + name_len + email_len, sizeof inbox_bench_people_buf, &total)) {
        return false;
    }
    memcpy(inbox_bench_people_buf, &event, sizeof event);
    memcpy(inbox_bench_people_buf + sizeof event, name, name_len);
    memcpy(inbox_bench_people_buf + sizeof event + name_len, email, email_len);
    return inbox_bench_people_send(bench, INBOX_FOREIGN_PEOPLE_ADDED, inbox_bench_people_buf, total);
}

bool inbox_bench_remove_person(inbox_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return inbox_bench_people_send(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool inbox_bench_grant(inbox_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES],
                       uint8_t enabled) {
    mail_access_set event = {.end_utc = 0, .person = person, .enabled = enabled};
    if (thread_id != NULL) memcpy(event.thread_id, thread_id, MAIL_ID_BYTES);
    return inbox_bench_step(bench, MAIL_ACCESS_SET, &event, sizeof event) == EVSTEP_DONE;
}

bool inbox_bench_erase_thread(inbox_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_thread_erased event = {.erased_utc = INBOX_BENCH_START_UTC, .person = person};
    memcpy(event.thread_id, thread_id, MAIL_ID_BYTES);
    return inbox_bench_step(bench, MAIL_THREAD_ERASED, &event, sizeof event) == EVSTEP_DONE;
}

bool inbox_bench_mail_call(inbox_bench *bench, const inbox_bench_mail_req *spec) {
    uint32_t len_u32 = 0;
    uint32_t req_u32 = 0;
    call_request req;
    rawfile_origin origin = {.system = INBOX_BENCH_FRONT + 1U, .seq = bench->next_seq};
    inbox_bench_event wrapped;
    if (!inbox_bench_people_bytes_ok(strlen(spec->args_json), 4096, &len_u32)) return false;
    if (!inbox_bench_people_bytes_ok(sizeof req, UINT32_MAX, &req_u32)) return false;
    req = (call_request){.ticket = {.conn = bench->next_seq, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1,
                         .address = {.system = INBOX_BENCH_SYSTEM_NUM, .slot = INBOX_MAIL_SLOT},
                         .args_bytes = len_u32};
    memcpy(inbox_bench_people_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(inbox_bench_people_buf + sizeof req, spec->args_json, len_u32);
    wrapped = (inbox_bench_event){.origin = &origin, .kind = INBOX_FOREIGN_CALL_REQUEST_8,
                                  .payload = inbox_bench_people_buf, .len = req_u32 + len_u32};
    return inbox_bench_step_event(bench, &wrapped) == EVSTEP_DONE;
}

static bool inbox_bench_copy_call_reply(const rawfile_record *rec, call_reply *fixed, char *text, size_t cap) {
    core_buf_t render;
    if (rec->head.kind != MAIL_CALL_REPLY || rec->head.len < sizeof *fixed) return false;
    memcpy(fixed, rec->payload, sizeof *fixed);
    if (rec->head.len != sizeof *fixed + fixed->bytes) return false;
    if (!core_buf_init(&render, text, cap)) return false;
    if (rows_render(rec->payload + sizeof *fixed, fixed->bytes, &render) != ROWS_RENDERED) return false;
    {
        size_t used = core_buf_len(&render);
        uint32_t used32 = 0;
        if (used > UINT32_MAX) return false;
        memcpy(&used32, &used, sizeof used32);
        fixed->bytes = used32;
    }
    return true;
}

bool inbox_bench_last_call_reply(const inbox_bench *bench, call_reply *fixed, char *text, size_t cap) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (inbox_bench_copy_call_reply(&rec, fixed, text, cap)) found = true;
        offset += rec.size;
    }
    return found;
}

bool inbox_bench_last_inbox_viewed(const inbox_bench *bench, mail_inbox_viewed *viewed) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == MAIL_INBOX_VIEWED && rec.head.len == sizeof *viewed) {
            memcpy(viewed, rec.payload, sizeof *viewed);
            found = true;
        }
        offset += rec.size;
    }
    return found;
}

void inbox_bench_hex(const uint8_t *bytes, size_t count, char *result) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        result[index * 2U] = digits[(bytes[index] >> 4U) & 0x0FU];
        result[index * 2U + 1U] = digits[bytes[index] & 0x0FU];
    }
    result[count * 2U] = '\0';
}

static bool inbox_bench_rec_has(const rawfile_record *rec, const char *forbidden, size_t need) {
    if (rec->head.kind != MAIL_INBOX_VIEWED && rec->head.kind != MAIL_INBOX_ANSWERED &&
        rec->head.kind != MAIL_CALL_REPLY) {
        return false;
    }
    for (uint32_t pos = 0; pos + need <= rec->head.len; pos++) {
        if (memcmp(rec->payload + pos, forbidden, need) == 0) return true;
    }
    return false;
}

bool inbox_bench_audit_lacks(const inbox_bench *bench, const char *forbidden) {
    uint32_t offset = 0;
    size_t need = strlen(forbidden);
    rawfile_record rec;
    if (need == 0U) return true;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (inbox_bench_rec_has(&rec, forbidden, need)) return false;
        offset += rec.size;
    }
    return true;
}

const inbox_view_audit_book *inbox_bench_audit(const inbox_bench *bench) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&bench->plan, 0, "mail.inbox_audit");
    return evplan_state(&bench->plan, 0, sel, &bytes);
}

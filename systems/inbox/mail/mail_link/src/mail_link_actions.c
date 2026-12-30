#include <string.h>

#include "systems/inbox/mail/mail_link/src/mail_link_internal.h"

static const char *const mail_link_link_keys[] = {"thread_id", "person_id", "reason", "confirm"};
static const char *const mail_link_unlink_keys[] = {"thread_id", "confirm"};

static bool mail_link_person_active(const inbox_view_roles_book *roles, uint32_t person_id) {
    const inbox_view_person *slot;
    if (person_id == 0U || person_id > INBOX_VIEW_PEOPLE_CAP) return false;
    slot = &roles->people[person_id - 1U];
    return (slot->held & INBOX_VIEW_HAS_ACTIVE) != 0U && slot->active != 0U;
}

static bool mail_link_thread_visible(const mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    inbox_view_verdict_query query = {
        .messages = run->messages, .access = run->access, .caller = &run->caller,
        .thread_id = thread_id, .now_utc = run->now_utc};
    return inbox_view_thread_verdict_at(&query) == INBOX_VIEW_VISIBLE_ALLOWED;
}

static bool mail_link_confirm_link_ok(const mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                      uint32_t person_id) {
    args_field field = {.name = "confirm", .missing = "bad", .wrong = "bad"};
    core_str_t given = {NULL, 0};
    mail_link_writer writer;
    char want[MAIL_LINK_CONFIRM_BYTES];
    if (args_string(run->reader, &field, &given) != ARGS_GIVEN) return false;
    mail_link_writer_init(&writer, want, sizeof want);
    mail_link_put_cstr(&writer, "link thread ");
    mail_link_put_hex(&writer, thread_id, MAIL_ID_BYTES);
    mail_link_put_cstr(&writer, " to person ");
    mail_link_put_u64(&writer, person_id);
    if (writer.overflow || given.len != writer.used) return false;
    return memcmp(given.ptr, want, writer.used) == 0;
}

static bool mail_link_confirm_unlink_ok(const mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    args_field field = {.name = "confirm", .missing = "bad", .wrong = "bad"};
    core_str_t given = {NULL, 0};
    mail_link_writer writer;
    char want[MAIL_LINK_CONFIRM_BYTES];
    if (args_string(run->reader, &field, &given) != ARGS_GIVEN) return false;
    mail_link_writer_init(&writer, want, sizeof want);
    mail_link_put_cstr(&writer, "unlink thread ");
    mail_link_put_hex(&writer, thread_id, MAIL_ID_BYTES);
    if (writer.overflow || given.len != writer.used) return false;
    return memcmp(given.ptr, want, writer.used) == 0;
}

static void mail_link_reply_linked(const mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                   uint32_t person_id) {
    mail_link_writer writer;
    mail_link_writer_init(&writer, run->scratch->text, sizeof run->scratch->text);
    mail_link_put_cstr(&writer, "{\"linked\":true,\"thread_id\":\"");
    mail_link_put_hex(&writer, thread_id, MAIL_ID_BYTES);
    mail_link_put_cstr(&writer, "\",\"person_id\":");
    mail_link_put_u64(&writer, person_id);
    mail_link_put_cstr(&writer, "}\n");
    if (writer.overflow || writer.used >= sizeof run->scratch->text) {
        mail_link_reply(run, "Error: reply buffer overflow.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->scratch->text[writer.used] = '\0';
    mail_link_reply(run, run->scratch->text, 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static void mail_link_reply_unlinked(const mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_writer writer;
    mail_link_writer_init(&writer, run->scratch->text, sizeof run->scratch->text);
    mail_link_put_cstr(&writer, "{\"unlinked\":true,\"thread_id\":\"");
    mail_link_put_hex(&writer, thread_id, MAIL_ID_BYTES);
    mail_link_put_cstr(&writer, "\"}\n");
    if (writer.overflow || writer.used >= sizeof run->scratch->text) {
        mail_link_reply(run, "Error: reply buffer overflow.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->scratch->text[writer.used] = '\0';
    mail_link_reply(run, run->scratch->text, 0U, MAIL_INBOX_AUDIT_ALLOWED);
}

static bool mail_link_read_link_args(mail_link_run *run, uint8_t thread_id[MAIL_ID_BYTES],
                                     uint32_t *person_id) {
    uint64_t raw_person = 0;
    if (!mail_link_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES)) {
        mail_link_reply(run, "Refused: invalid thread_id.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    memcpy(run->viewed->thread_id, thread_id, MAIL_ID_BYTES);
    if (!mail_link_read_u64_req(run, "person_id", &raw_person) || raw_person < 1U ||
        !mail_link_narrow_u32(raw_person, person_id)) {
        mail_link_reply(run, "Refused: invalid person_id.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    if (!mail_link_read_reason(run)) {
        mail_link_reply(run, "Refused: reason must be 1 to 128 bytes of plain UTF-8 without control characters.\n",
                        1U, MAIL_INBOX_AUDIT_INVALID);
        return false;
    }
    return true;
}

static bool mail_link_check_link_ready(mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                       uint32_t person_id) {
    if (!mail_link_thread_visible(run, thread_id)) {
        mail_link_reply(run, inbox_view_not_found_text(), 1U, MAIL_INBOX_AUDIT_NOT_FOUND);
        return false;
    }
    if (!mail_link_person_active(run->roles, person_id)) {
        mail_link_reply(run, "Refused: person is unknown or removed.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    if (mail_messages_thread_person(run->messages, thread_id) != 0U) {
        mail_link_reply(run, "Refused: thread is already linked to a person.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    return true;
}

static void mail_link_exec_link(mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES], uint32_t person_id) {
    mail_thread_linked fact = {.linked_utc = run->now_utc, .person_id = person_id,
                               .linked_by = run->caller.person};
    if (!mail_link_check_link_ready(run, thread_id, person_id)) return;
    memcpy(fact.thread_id, thread_id, MAIL_ID_BYTES);
    if (!mail_link_emit_thread_linked(run->out, &fact)) {
        mail_link_reply(run, "Error: failed to emit link.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->viewed->items = 1U;
    mail_link_reply_linked(run, thread_id, person_id);
}

void mail_link_handle_link(mail_link_run *run) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t person_id = 0U;
    if (!mail_link_keys_ok(run, mail_link_link_keys, sizeof mail_link_link_keys / sizeof mail_link_link_keys[0])) return;
    if (!mail_link_read_link_args(run, thread_id, &person_id)) return;
    if (!mail_link_confirm_link_ok(run, thread_id, person_id)) {
        mail_link_reply(run, "Refused: confirm must match 'link thread <thread_id> to person <person_id>'.\n",
                        1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    mail_link_exec_link(run, thread_id, person_id);
}

static void mail_link_emit_unlink(mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES],
                                  uint32_t linked_person) {
    mail_thread_unlinked fact = {.unlinked_utc = run->now_utc, .person_id = linked_person,
                                 .unlinked_by = run->caller.person};
    memcpy(fact.thread_id, thread_id, MAIL_ID_BYTES);
    if (!mail_link_emit_thread_unlinked(run->out, &fact)) {
        mail_link_reply(run, "Error: failed to emit unlink.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->viewed->items = 1U;
    mail_link_reply_unlinked(run, thread_id);
}

static void mail_link_exec_unlink(mail_link_run *run, const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t linked_person;
    if (!mail_link_thread_visible(run, thread_id)) {
        mail_link_reply(run, inbox_view_not_found_text(), 1U, MAIL_INBOX_AUDIT_NOT_FOUND);
        return;
    }
    linked_person = mail_messages_thread_person(run->messages, thread_id);
    if (linked_person == 0U) {
        mail_link_reply(run, "Unchanged: thread is not linked to a person.\n", 0U, MAIL_INBOX_AUDIT_ALLOWED);
        return;
    }
    mail_link_emit_unlink(run, thread_id, linked_person);
}

void mail_link_handle_unlink(mail_link_run *run) {
    uint8_t thread_id[MAIL_ID_BYTES];
    if (!mail_link_keys_ok(run, mail_link_unlink_keys, sizeof mail_link_unlink_keys / sizeof mail_link_unlink_keys[0])) return;
    if (!mail_link_read_hex_req(run, "thread_id", thread_id, MAIL_ID_BYTES)) {
        mail_link_reply(run, "Refused: invalid thread_id.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    memcpy(run->viewed->thread_id, thread_id, MAIL_ID_BYTES);
    if (!mail_link_confirm_unlink_ok(run, thread_id)) {
        mail_link_reply(run, "Refused: confirm must match 'unlink thread <thread_id>'.\n",
                        1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    mail_link_exec_unlink(run, thread_id);
}

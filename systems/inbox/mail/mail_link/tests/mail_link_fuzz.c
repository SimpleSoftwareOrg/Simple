#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

enum {
    MAIL_LINK_AUDIT_FUZZ_HEADER = 16,
    MAIL_LINK_AUDIT_FUZZ_JSON_MAX = 512,
    MAIL_LINK_AUDIT_FUZZ_OUT_MAX = 1024,
    MAIL_LINK_AUDIT_FUZZ_OUT_EVENTS = 8,
    MAIL_LINK_AUDIT_FUZZ_THREADS = 5
};

static mail_link_bench mail_link_audit_fuzz_bench;
static char mail_link_audit_fuzz_json[MAIL_LINK_AUDIT_FUZZ_JSON_MAX];
static char mail_link_audit_fuzz_raw_json[MAIL_LINK_AUDIT_FUZZ_JSON_MAX];
static char mail_link_audit_fuzz_hex_texts[MAIL_LINK_AUDIT_FUZZ_THREADS][33];
static uint8_t mail_link_audit_fuzz_threads[MAIL_LINK_AUDIT_FUZZ_THREADS][MAIL_ID_BYTES];
static mail_link_scratch mail_link_audit_fuzz_scratch;
static unsigned char mail_link_audit_fuzz_out_bytes[MAIL_LINK_AUDIT_FUZZ_OUT_MAX];
static uint16_t mail_link_audit_fuzz_out_kinds[MAIL_LINK_AUDIT_FUZZ_OUT_EVENTS];
static uint32_t mail_link_audit_fuzz_out_offsets[MAIL_LINK_AUDIT_FUZZ_OUT_EVENTS];
static uint32_t mail_link_audit_fuzz_out_lengths[MAIL_LINK_AUDIT_FUZZ_OUT_EVENTS];
static uint32_t mail_link_audit_fuzz_out_used;
static uint32_t mail_link_audit_fuzz_out_count;
static uint16_t mail_link_audit_fuzz_out_refuse_kind;
static bool mail_link_audit_fuzz_out_refuse_all;
static bool mail_link_audit_fuzz_scratch_null;
static uint32_t mail_link_audit_fuzz_scratch_bytes;

static const uint8_t mail_link_audit_fuzz_callers[] = {0U, 1U, 1U, 1U, 2U, 3U, 4U};
static const uint32_t mail_link_audit_fuzz_people[] = {
    0U, 1U, 1U, 1U, 2U, 3U, 4U, 5U, 128U, 129U, 4294967295U};
static const uint16_t mail_link_audit_fuzz_tools[] = {
    17U, 17U, 17U, 18U, 18U, 0U, 16U, 19U, 159U, 160U, 65535U};
static const uint16_t mail_link_audit_fuzz_systems[] = {8U, 8U, 8U, 0U, 1U, 9U, 16U, 17U};
static const uint16_t mail_link_audit_fuzz_slots[] = {1U, 1U, 1U, 0U, 2U, 5U};

static const char *const mail_link_audit_fuzz_link_templates[] = {
    "{",
    "[]",
    "{\"bogus\":1}",
    "{\"thread_id\":\"<TID>\",\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":7,\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"0123456789abcdef0123456789abcde\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"0123456789abcdef0123456789abcdef0\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"ABCDEF0123456789ABCDEF0123456789\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"00000000000000000000000000000000\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":\"2\",\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":0,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":-1,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":1.5,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":4294967296,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":9223372036854775808,\"reason\":\"ok\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":3,\"reason\":\"ok\",\"confirm\":\"link thread <TID> to person 3\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":5,\"reason\":\"ok\",\"confirm\":\"link thread <TID> to person 5\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":7,\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"   \",\"confirm\":\"x\"}",
    ("{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
     "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
     "\"confirm\":\"x\"}"),
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"bad\\nline\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"\\u0080\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":7}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"Link thread <TID> to person 2\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"link threqd <TID> to person 2\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"link thread <TID> to person 2 \"}",
    ("{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\","
     "\"confirm\":\"link thread 0123456789abcdef0123456789abcdef to person 2\"}"),
    ("{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\","
     "\"confirm\":\"link thread <TID> to person 3\"}"),
    "{\"thread_id\":\"<TID>\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":\"link thread <TID> to person 2\"}",
    "{\"thread_id\":\"<TID>\",\"person_id\":4,\"reason\":\"ok\",\"confirm\":\"link thread <TID> to person 4\"}"
};

static const char *const mail_link_audit_fuzz_unlink_templates[] = {
    "{",
    "[]",
    "{\"bogus\":1}",
    "{\"thread_id\":\"<TID>\",\"thread_id\":\"<TID>\",\"confirm\":\"x\"}",
    "{\"confirm\":\"x\"}",
    "{\"thread_id\":7,\"confirm\":\"x\"}",
    "{\"thread_id\":\"0123456789abcdef0123456789abcde\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"0123456789abcdef0123456789abcdef0\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"ABCDEF0123456789ABCDEF0123456789\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"00000000000000000000000000000000\",\"confirm\":\"x\"}",
    "{\"thread_id\":\"<TID>\"}",
    "{\"thread_id\":\"<TID>\",\"confirm\":7}",
    "{\"thread_id\":\"<TID>\",\"confirm\":\"Unlink thread <TID>\"}",
    "{\"thread_id\":\"<TID>\",\"confirm\":\"unlInk thread <TID>\"}",
    "{\"thread_id\":\"<TID>\",\"confirm\":\"unlink thread <TID> \"}",
    "{\"thread_id\":\"<TID>\",\"confirm\":\"unlink thread 0123456789abcdef0123456789abcdef\"}",
    ("{\"thread_id\":\"0123456789abcdef0123456789abcdef\","
     "\"confirm\":\"Unlink thread 0123456789abcdef0123456789abcdef\"}"),
    "{\"thread_id\":\"<TID>\",\"confirm\":\"unlink thread <TID>\"}"
};

static void mail_link_audit_fuzz_fill_hexes(uint32_t index) {
    mail_link_bench_hex(mail_link_audit_fuzz_threads[index], MAIL_ID_BYTES,
                        mail_link_audit_fuzz_hex_texts[index]);
}

static bool mail_link_audit_fuzz_expire(uint8_t msg_tag, uint8_t thread_tag) {
    uint8_t ext_hash[MAIL_HASH_BYTES];
    uint8_t thread_hash[MAIL_HASH_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    memset(ext_hash, msg_tag, sizeof ext_hash);
    memset(thread_hash, thread_tag, sizeof thread_hash);
    if (!mail_messages_derive_id(1U, ext_hash, thread_hash, message_id)) return false;
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, message_id, MAIL_ID_BYTES);
    memset(removed.blob_hash, (uint8_t)(msg_tag ^ 0x5AU), MAIL_HASH_BYTES);
    removed.removed_utc = mail_link_audit_fuzz_bench.time_us / 1000000LL;
    removed.channel = 1U;
    removed.reason = 1U;
    return mail_link_bench_fold_raw(&mail_link_audit_fuzz_bench, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static bool mail_link_audit_fuzz_link_stored(uint32_t index) {
    mail_thread_linked linked = {.linked_utc = 1769940000, .person_id = 2U, .linked_by = 1U};
    memcpy(linked.thread_id, mail_link_audit_fuzz_threads[index], MAIL_ID_BYTES);
    return mail_link_bench_fold_raw(&mail_link_audit_fuzz_bench, MAIL_THREAD_LINKED, &linked, sizeof linked);
}

static bool mail_link_audit_fuzz_seed_people(void) {
    if (!mail_link_bench_open(&mail_link_audit_fuzz_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_fuzz_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_fuzz_bench, 1U, "Owner", "owner-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_fuzz_bench, 2U, "Guest", "guest-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_fuzz_bench, 3U, "Gone", "gone-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_fuzz_bench, 4U, "Other", "other-fake@example.invalid")) {
        return false;
    }
    return mail_link_bench_remove_person(&mail_link_audit_fuzz_bench, 3U);
}

static bool mail_link_audit_fuzz_seed_threads(void) {
    static const uint8_t msg_tags[] = {0x11U, 0x12U, 0x13U, 0x14U};
    memset(mail_link_audit_fuzz_threads[4], 0x77, MAIL_ID_BYTES);
    for (uint32_t index = 0; index < 4U; index++) {
        mail_link_msg_spec msg = {.channel = 1U, .msg_tag = msg_tags[index],
                                  .thread_tag = (uint8_t)(msg_tags[index] + 0x10U),
                                  .out_thread = mail_link_audit_fuzz_threads[index]};
        if (!mail_link_bench_receive(&mail_link_audit_fuzz_bench, &msg)) return false;
    }
    if (!mail_link_bench_erase(&mail_link_audit_fuzz_bench, 1U, mail_link_audit_fuzz_threads[1])) return false;
    if (!mail_link_audit_fuzz_expire(0x13U, 0x23U)) return false;
    if (!mail_link_audit_fuzz_link_stored(3U)) return false;
    for (uint32_t index = 0; index < MAIL_LINK_AUDIT_FUZZ_THREADS; index++) mail_link_audit_fuzz_fill_hexes(index);
    return true;
}

static bool mail_link_audit_fuzz_seed(void) {
    return mail_link_audit_fuzz_seed_people() && mail_link_audit_fuzz_seed_threads();
}

static void mail_link_audit_fuzz_mutate(const uint8_t *data) {
    if ((data[0] & 1U) != 0U) (void)mail_link_bench_remove_person(&mail_link_audit_fuzz_bench, 1U);
    if ((data[0] & 2U) != 0U) (void)mail_link_bench_remove_person(&mail_link_audit_fuzz_bench, 2U);
}

static bool mail_link_audit_fuzz_template(const char *template_text, const char *hex, char *out) {
    const char *token = "<TID>";
    size_t token_len = 5U;
    size_t used = 0U;
    const char *cursor = template_text;
    while (*cursor != '\0') {
        const char *found = strstr(cursor, token);
        size_t chunk = found == NULL ? strlen(cursor) : (size_t)(found - cursor);
        if (used + chunk + (found == NULL ? 0U : 32U) >= MAIL_LINK_AUDIT_FUZZ_JSON_MAX) return false;
        memcpy(out + used, cursor, chunk);
        used += chunk;
        if (found == NULL) break;
        memcpy(out + used, hex, 32U);
        used += 32U;
        cursor = found + token_len;
    }
    out[used] = '\0';
    return true;
}

static bool mail_link_audit_fuzz_narrow(const char *text, uint32_t *out) {
    size_t length = strlen(text);
    uint32_t small = 0;
    if (length > UINT32_MAX || out == NULL) return false;
    memcpy(&small, &length, sizeof small);
    *out = small;
    return true;
}

static void mail_link_audit_fuzz_structured(const uint8_t *data) {
    static const char *const empty = "{}";
    uint16_t tool = mail_link_audit_fuzz_tools[data[4] % 11U];
    uint8_t caller = mail_link_audit_fuzz_callers[data[2] % 7U];
    uint32_t person = mail_link_audit_fuzz_people[data[3] % 11U];
    uint32_t thread = data[11] % MAIL_LINK_AUDIT_FUZZ_THREADS;
    const char *template_text = empty;
    if (tool == 17U) {
        template_text = mail_link_audit_fuzz_link_templates[
            data[10] % (sizeof mail_link_audit_fuzz_link_templates / sizeof mail_link_audit_fuzz_link_templates[0])];
    } else if (tool == 18U) {
        template_text = mail_link_audit_fuzz_unlink_templates[
            data[10] % (sizeof mail_link_audit_fuzz_unlink_templates / sizeof mail_link_audit_fuzz_unlink_templates[0])];
    }
    if (!mail_link_audit_fuzz_template(template_text, mail_link_audit_fuzz_hex_texts[thread],
                                       mail_link_audit_fuzz_json)) return;
    mail_link_call_spec spec = {.caller = caller, .person = person, .tool = tool,
                                .args_json = mail_link_audit_fuzz_json};
    (void)mail_link_bench_call(&mail_link_audit_fuzz_bench, &spec);
}

static void mail_link_audit_fuzz_raw_call(const uint8_t *data, size_t size) {
    size_t length = size > MAIL_LINK_AUDIT_FUZZ_HEADER ? size - MAIL_LINK_AUDIT_FUZZ_HEADER : 0U;
    if (length > MAIL_LINK_AUDIT_FUZZ_JSON_MAX - 1U) length = MAIL_LINK_AUDIT_FUZZ_JSON_MAX - 1U;
    for (size_t index = 0; index < length; index++) {
        uint8_t byte = data[MAIL_LINK_AUDIT_FUZZ_HEADER + index];
        mail_link_audit_fuzz_raw_json[index] = byte == 0U ? ' ' : (char)byte;
    }
    mail_link_audit_fuzz_raw_json[length] = '\0';
    mail_link_call_spec spec = {.caller = mail_link_audit_fuzz_callers[data[2] % 7U],
                                .person = mail_link_audit_fuzz_people[data[3] % 11U],
                                .tool = mail_link_audit_fuzz_tools[data[4] % 11U],
                                .args_json = mail_link_audit_fuzz_raw_json};
    (void)mail_link_bench_call(&mail_link_audit_fuzz_bench, &spec);
}

static unsigned char *mail_link_audit_fuzz_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t position = mail_link_audit_fuzz_out_used;
    (void)out;
    if (mail_link_audit_fuzz_out_refuse_all || kind == mail_link_audit_fuzz_out_refuse_kind) return NULL;
    if (mail_link_audit_fuzz_out_count >= MAIL_LINK_AUDIT_FUZZ_OUT_EVENTS) return NULL;
    if (length > MAIL_LINK_AUDIT_FUZZ_OUT_MAX - position) return NULL;
    mail_link_audit_fuzz_out_kinds[mail_link_audit_fuzz_out_count] = kind;
    mail_link_audit_fuzz_out_offsets[mail_link_audit_fuzz_out_count] = position;
    mail_link_audit_fuzz_out_lengths[mail_link_audit_fuzz_out_count] = length;
    mail_link_audit_fuzz_out_count += 1U;
    mail_link_audit_fuzz_out_used = position + length;
    memset(mail_link_audit_fuzz_out_bytes + position, 0, length);
    return mail_link_audit_fuzz_out_bytes + position;
}

static void mail_link_audit_fuzz_commit(ev_out *out) {
    (void)out;
}

static void *mail_link_audit_fuzz_scratch_fn(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = mail_link_audit_fuzz_scratch_bytes;
    if (mail_link_audit_fuzz_scratch_null) return NULL;
    return &mail_link_audit_fuzz_scratch;
}

static void mail_link_audit_fuzz_out_reset(const uint8_t *data) {
    mail_link_audit_fuzz_out_used = 0U;
    mail_link_audit_fuzz_out_count = 0U;
    mail_link_audit_fuzz_out_refuse_kind = EV_NO_KIND;
    mail_link_audit_fuzz_out_refuse_all = false;
    mail_link_audit_fuzz_scratch_null = (data[15] & 3U) == 1U;
    mail_link_audit_fuzz_scratch_bytes = (data[15] & 3U) == 2U ? 1U : (uint32_t)sizeof mail_link_audit_fuzz_scratch;
    switch (data[12] % 5U) {
        case 1U: mail_link_audit_fuzz_out_refuse_all = true; break;
        case 2U: mail_link_audit_fuzz_out_refuse_kind = MAIL_THREAD_LINKED; break;
        case 3U: mail_link_audit_fuzz_out_refuse_kind = MAIL_THREAD_UNLINKED; break;
        case 4U: mail_link_audit_fuzz_out_refuse_kind = MAIL_CALL_REPLY; break;
        default: break;
    }
}

static ev_view mail_link_audit_fuzz_view(const char *args, uint32_t args_bytes, uint8_t missing_bits) {
    static ev_view_read reads[4];
    reads[0] = (ev_view_read){.state = (missing_bits & 1U) != 0U ? NULL : mail_link_bench_messages(),
                              .bytes = sizeof(mail_messages_book)};
    reads[1] = (ev_view_read){.state = (missing_bits & 2U) != 0U ? NULL : mail_link_audit_bench_roles(),
                              .bytes = sizeof(inbox_view_roles_book)};
    reads[2] = (ev_view_read){.state = (missing_bits & 4U) != 0U ? NULL : mail_link_audit_bench_access(),
                              .bytes = sizeof(inbox_view_access_book)};
    reads[3] = (ev_view_read){.state = (missing_bits & 8U) != 0U ? NULL : mail_link_bench_audit(),
                              .bytes = sizeof(mail_link_audit_book)};
    return (ev_view){.reads = reads, .slots = NULL, .tail = (const unsigned char *)args,
                     .blob = NULL, .host = NULL, .read_count = 4U, .tail_bytes = args_bytes,
                     .slot_count = 0U, .system = 8U, .base = EV_SCOPE_KINDS, .reserved = 0U};
}

static const ev_out_ops mail_link_audit_fuzz_out_ops = {
    .reserve = mail_link_audit_fuzz_reserve,
    .commit = mail_link_audit_fuzz_commit,
    .scratch = mail_link_audit_fuzz_scratch_fn,
};

static void mail_link_audit_fuzz_direct_invoke(const call_request *request, const char *args,
                                               uint32_t tail_bytes, uint8_t missing_bits) {
    ev_head head = {.kind = MAIL_CALL_ASKED, .len = sizeof *request, .time_us = 1769940000000000LL};
    ev_view view = mail_link_audit_fuzz_view(args, tail_bytes, missing_bits);
    ev_out out = {.ops = &mail_link_audit_fuzz_out_ops, .host = NULL};
    const unsigned char *payload = (const unsigned char *)request;
    mail_link_module.handlers[0].handle(&view, &head, payload, &out);
}

static void mail_link_audit_fuzz_direct(const uint8_t *data) {
    uint16_t tool = mail_link_audit_fuzz_tools[data[4] % 11U];
    uint32_t thread = (data[11] & 1U) != 0U ? 3U : 0U;
    const char *template_text = "{}";
    uint32_t args_length = 0;
    call_request request;
    if (tool == 17U) {
        template_text = mail_link_audit_fuzz_link_templates[
            sizeof mail_link_audit_fuzz_link_templates / sizeof mail_link_audit_fuzz_link_templates[0] - 2U];
    } else if (tool == 18U) {
        template_text = mail_link_audit_fuzz_unlink_templates[
            sizeof mail_link_audit_fuzz_unlink_templates / sizeof mail_link_audit_fuzz_unlink_templates[0] - 1U];
    }
    if (!mail_link_audit_fuzz_template(template_text, mail_link_audit_fuzz_hex_texts[thread],
                                       mail_link_audit_fuzz_json)) return;
    if (!mail_link_audit_fuzz_narrow(mail_link_audit_fuzz_json, &args_length)) return;
    mail_link_audit_fuzz_out_reset(data);
    request = (call_request){.ticket = {.conn = 1U, .person = mail_link_audit_fuzz_people[data[3] % 11U],
                                        .tool = tool, .caller = mail_link_audit_fuzz_callers[data[2] % 7U],
                                        .reserved = (uint8_t)(data[5] & 1U)},
                              .starts = 1U,
                              .address = {.system = mail_link_audit_fuzz_systems[data[6] % 8U],
                                          .slot = mail_link_audit_fuzz_slots[data[7] % 6U]},
                              .args_bytes = args_length};
    if ((data[8] & 3U) == 1U) request.args_bytes = 65473U;
    else if ((data[8] & 3U) == 2U) request.args_bytes = args_length + 1U;
    else if ((data[8] & 3U) == 3U) request.args_bytes = args_length == 0U ? 0U : args_length - 1U;
    mail_link_audit_fuzz_direct_invoke(&request, mail_link_audit_fuzz_json, args_length,
                                       (uint8_t)(data[14] & 15U));
}

static void mail_link_audit_fuzz_fold(const uint8_t *data) {
    static const uint8_t outcomes[] = {0U, 1U, 2U, 3U, 4U, 5U};
    static const uint8_t actions[] = {0U, 1U, 2U, 3U};
    static const uint8_t callers[] = {0U, 1U, 2U, 3U, 4U};
    mail_link_viewed viewed = {.conn = data[3], .person = mail_link_audit_fuzz_people[data[4] % 11U],
                               .items = data[5], .action = actions[data[6] % 4U],
                               .outcome = outcomes[data[7] % 6U], .caller = callers[data[8] % 5U]};
    memcpy(viewed.thread_id, mail_link_audit_fuzz_threads[data[11] % MAIL_LINK_AUDIT_FUZZ_THREADS],
           MAIL_ID_BYTES);
    viewed.reserved[0] = (uint8_t)(data[9] & 1U);
    if (data[13] == 1U) mail_link_audit_fuzz_bench.time_us = INT64_MAX;
    else if (data[13] == 2U) mail_link_audit_fuzz_bench.time_us = INT64_MIN;
    else if (data[13] == 3U) mail_link_audit_fuzz_bench.time_us = -1;
    (void)mail_link_bench_fold_raw(&mail_link_audit_fuzz_bench, MAIL_LINK_VIEWED, &viewed, sizeof viewed);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (data == NULL || size < MAIL_LINK_AUDIT_FUZZ_HEADER) return 0;
    if (!mail_link_audit_fuzz_seed()) return 0;
    mail_link_audit_fuzz_direct(data);
    mail_link_audit_fuzz_mutate(data);
    if ((data[9] & 1U) == 0U) mail_link_audit_fuzz_structured(data);
    else mail_link_audit_fuzz_raw_call(data, size);
    mail_link_audit_fuzz_fold(data);
    return 0;
}

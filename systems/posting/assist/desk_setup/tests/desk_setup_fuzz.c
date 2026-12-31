#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { DESK_SETUP_AUDIT_FUZZ_HEADER = 24, DESK_SETUP_AUDIT_FUZZ_RAW_MAX = 300 };

static desk_setup_bench desk_setup_audit_fuzz_bench;
static bool desk_setup_audit_fuzz_ready;
static char desk_setup_audit_fuzz_args_buffer[DESK_SETUP_AUDIT_FUZZ_RAW_MAX + 1u];
static unsigned char desk_setup_audit_fuzz_event_buffer[512];
static unsigned char desk_setup_audit_fuzz_direct_args[256];
static unsigned char desk_setup_audit_fuzz_direct_data[1024];
static unsigned char desk_setup_audit_fuzz_request_bytes[sizeof(call_request)];
static ev_view_read desk_setup_audit_fuzz_direct_reads[3];
static desk_setup_scratch desk_setup_audit_fuzz_scratch_area;
static uint32_t desk_setup_audit_fuzz_direct_used;
static bool desk_setup_audit_fuzz_direct_allow;
static bool desk_setup_audit_fuzz_direct_scratch_null;
static uint32_t desk_setup_audit_fuzz_direct_scratch_bytes;
static const uint16_t desk_setup_audit_fuzz_emit_tools[] = {4u, 5u, 6u, 7u};
static const char *const desk_setup_audit_fuzz_direct_valid_args[] = {
    "{\"person\":2,\"enabled\":true}",
    "{\"channel\":1,\"site_id\":42,\"flags\":1}",
    "{\"lease_minutes\":30}",
    "{\"channel\":2,\"name\":\"site_pb\",\"playbook_hash\":\"abababababababababababababababababababababababababababababababab\"}"
};

static const char *const desk_setup_audit_fuzz_show_args[] = {
    "{}",
    "{\"channel\":0}",
    "{\"channel\":17}",
    "{\"channel\":\"1\"}",
    "{\"channel\":1,\"extra\":0}",
    "{\"channel\":1,\"channel\":2}",
    "{\"channel\":1}",
    "{\"channel\":"
};

static const char *const desk_setup_audit_fuzz_caller_args[] = {
    "{}",
    "{\"person\":1}",
    "{\"enabled\":true}",
    "{\"person\":0,\"enabled\":true}",
    "{\"person\":4294967296,\"enabled\":true}",
    "{\"person\":2,\"enabled\":true}",
    "{\"person\":\"1\",\"enabled\":true}",
    "{\"person\":1,\"enabled\":1}",
    "{\"person\":1,\"enabled\":true,\"extra\":0}",
    "{\"person\":1,\"person\":2,\"enabled\":true}",
    "{\"person\":1,\"enabled\":true,\"enabled\":false}"
};

static const char *const desk_setup_audit_fuzz_site_args[] = {
    "{}",
    "{\"channel\":1,\"site_id\":42}",
    "{\"channel\":1,\"flags\":1}",
    "{\"site_id\":42,\"flags\":1}",
    "{\"channel\":\"1\",\"site_id\":42,\"flags\":1}",
    "{\"channel\":1,\"site_id\":\"42\",\"flags\":1}",
    "{\"channel\":1,\"site_id\":42,\"flags\":\"1\"}",
    "{\"channel\":0,\"site_id\":42,\"flags\":1}",
    "{\"channel\":17,\"site_id\":42,\"flags\":1}",
    "{\"channel\":1,\"site_id\":0,\"flags\":1}",
    "{\"channel\":1,\"site_id\":65536,\"flags\":1}",
    "{\"channel\":1,\"site_id\":42,\"flags\":4}",
    "{\"channel\":1,\"site_id\":42,\"flags\":1,\"extra\":0}",
    "{\"channel\":1,\"channel\":2,\"site_id\":42,\"flags\":1}",
    "{\"channel\":1,\"site_id\":42,\"flags\":1}"
};

static const char *const desk_setup_audit_fuzz_lease_args[] = {
    "{}",
    "{\"lease_minutes\":0}",
    "{\"lease_minutes\":121}",
    "{\"lease_minutes\":30}",
    "{\"lease_minutes\":\"30\"}",
    "{\"lease_minutes\":30,\"extra\":0}",
    "{\"lease_minutes\":30,\"lease_minutes\":31}",
    "{\"lease_minutes\":"
};

static const char *const desk_setup_audit_fuzz_playbook_args[] = {
    "{}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"ababababababababa"
    "bababababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"playbook"
    "_hash\":\"abababababababababababababababababababababababababababab"
    "abababab\"}",
    "{\"channel\":7,\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"playboo"
    "k_hash\":\"abababababababababababababababababababababababababababa"
    "babababab\"}",
    "{\"channel\":7,\"name\":\"1abc\",\"playbook_hash\":\"abababababababababab"
    "abababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"Abc\",\"playbook_hash\":\"ababababababababababa"
    "bababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"a-b\",\"playbook_hash\":\"ababababababababababa"
    "bababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"_abc\",\"playbook_hash\":\"abababababababababab"
    "abababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"\",\"playbook_hash\":\"abababababababababababab"
    "abababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"aaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"aaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"AAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"ggggggggggggggggg"
    "ggggggggggggggggggggggggggggggggggggggggggggggg\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"00000000000000000"
    "00000000000000000000000000000000000000000000000\"}",
    "{\"name\":\"site_pb\",\"playbook_hash\":\"ababababababababababababababa"
    "bababababababababababababababababab\"}",
    "{\"channel\":7,\"playbook_hash\":\"ababababababababababababababababab"
    "ababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"site_pb\"}",
    "{\"channel\":7,\"name\":5,\"playbook_hash\":\"ababababababababababababa"
    "bababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":5}",
    "{\"channel\":0,\"name\":\"site_pb\",\"playbook_hash\":\"ababababababababa"
    "bababababababababababababababababababababababab\"}",
    "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"ababababababababa"
    "bababababababababababababababababababababababab\",\"extra\":0}",
    "{\"channel\":7,\"name\":\"site_pb\",\"name\":\"site_pc\",\"playbook_hash\":\""
    "abababababababababababababababababababababababababababababababab"
    "\"}",
    "{\"channel\":7,\"name\":\"site_pb\"",
    "null"
};

static const uint32_t desk_setup_audit_fuzz_persons[] = {0u, 1u, 2u, 128u, 129u, 130u};
static const uint16_t desk_setup_audit_fuzz_sizes[] = {0u, 1u, 2u, 3u, 64u, 65u, 128u, 255u};
static const uint8_t desk_setup_audit_fuzz_byte_sizes[] = {0u, 1u, 2u, 3u, 64u, 65u, 255u};
static const uint32_t desk_setup_audit_fuzz_tails[] = {0u, 1u, 2u, 3u, 4u, 64u, 65u, 66u, 68u, 128u, 255u};
static const uint8_t desk_setup_audit_fuzz_counts[] = {0u, 1u, 4u, 5u};
static const uint16_t desk_setup_audit_fuzz_actions[] = {0u, 4u, 7u, 159u, 160u};
static const uint8_t desk_setup_audit_fuzz_callers[] = {0u, 1u, 3u, 4u};
static const uint8_t desk_setup_audit_fuzz_settings[] = {0u, 1u, 5u, 15u, 16u};
static const uint8_t desk_setup_audit_fuzz_outcomes[] = {0u, 1u, 4u, 5u};
static const uint8_t desk_setup_audit_fuzz_reasons[] = {0u, 1u, 63u, 64u};
static const uint32_t desk_setup_audit_fuzz_audit_lengths[] = {55u, 56u, 57u};
static const uint32_t desk_setup_audit_fuzz_removed_lengths[] = {7u, 8u, 9u};
static const uint16_t desk_setup_audit_fuzz_unknown_kinds[] = {0u, 1u, 65535u};
static const uint32_t desk_setup_audit_fuzz_unknown_lengths[] = {0u, 7u, 8u, 55u, 56u, 57u};
static const uint16_t desk_setup_audit_fuzz_tools[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 159u, 160u};
static const uint16_t desk_setup_audit_fuzz_systems[] = {0u, 1u, 7u, 17u};
static const uint16_t desk_setup_audit_fuzz_slots[] = {0u, 3u, 4u, 5u};

static void desk_setup_audit_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void desk_setup_audit_fuzz_seen(evtest_rc stepped) {
    desk_setup_audit_fuzz_require(stepped != EVTEST_ARG);
}

static const char *desk_setup_audit_fuzz_choose(const char *const *table, size_t count,
                                                uint8_t selector) {
    size_t index = (size_t)selector % count;
    return table[index];
}

static const char *desk_setup_audit_fuzz_args_for(uint16_t tool, uint8_t selector) {
    if (tool == 3u) {
        return desk_setup_audit_fuzz_choose(desk_setup_audit_fuzz_show_args,
            sizeof desk_setup_audit_fuzz_show_args / sizeof desk_setup_audit_fuzz_show_args[0], selector);
    }
    if (tool == 4u) {
        return desk_setup_audit_fuzz_choose(desk_setup_audit_fuzz_caller_args,
            sizeof desk_setup_audit_fuzz_caller_args / sizeof desk_setup_audit_fuzz_caller_args[0], selector);
    }
    if (tool == 5u) {
        return desk_setup_audit_fuzz_choose(desk_setup_audit_fuzz_site_args,
            sizeof desk_setup_audit_fuzz_site_args / sizeof desk_setup_audit_fuzz_site_args[0], selector);
    }
    if (tool == 6u) {
        return desk_setup_audit_fuzz_choose(desk_setup_audit_fuzz_lease_args,
            sizeof desk_setup_audit_fuzz_lease_args / sizeof desk_setup_audit_fuzz_lease_args[0], selector);
    }
    return desk_setup_audit_fuzz_choose(desk_setup_audit_fuzz_playbook_args,
        sizeof desk_setup_audit_fuzz_playbook_args / sizeof desk_setup_audit_fuzz_playbook_args[0], selector);
}

static void desk_setup_audit_fuzz_fill_callers(void) {
    desk_ask_state *ask = desk_setup_bench_ask_state();
    uint32_t person;
    for (person = 1u; person <= 16u; person++) {
        assist_desk_caller_set item = {.person = person, .enabled = 1u};
        ev_head head = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof item, .seq = person};
        (void)desk_ask_fold(ask, &head, &item);
    }
}

static void desk_setup_audit_fuzz_seed(const uint8_t *data) {
    const char *owners[1];
    const char *person_email = "owner@venue-example.test";
    if ((data[0] & 2u) != 0u) person_email = "OWNER@VENUE-EXAMPLE.TEST";
    if ((data[0] & 4u) != 0u) person_email = "staff@venue-example.test";
    if ((data[0] & 1u) != 0u) {
        desk_setup_audit_fuzz_seen(desk_setup_bench_add_person(&desk_setup_audit_fuzz_bench, 1u, "Owner", person_email));
        owners[0] = (data[0] & 8u) != 0u ? "OWNER@VENUE-EXAMPLE.TEST" : "owner@venue-example.test";
        desk_setup_audit_fuzz_seen(desk_setup_bench_seed_owners(&desk_setup_audit_fuzz_bench, owners, 1u, 100));
    }
    if ((data[0] & 16u) != 0u) {
        desk_setup_audit_fuzz_seen(desk_setup_bench_add_person(&desk_setup_audit_fuzz_bench, 2u, "Other",
                                          "staff@venue-example.test"));
    }
    if ((data[0] & 32u) != 0u) {
        desk_setup_audit_fuzz_seen(desk_setup_bench_remove_person(&desk_setup_audit_fuzz_bench, 1u, 200));
    }
    if ((data[0] & 64u) != 0u) desk_setup_audit_fuzz_fill_callers();
}

static void desk_setup_audit_fuzz_run_call(const uint8_t *data, size_t size) {
    static const uint16_t main_tools[] = {2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u};
    uint16_t tool = main_tools[data[2] % 8u];
    const char *args;
    if ((data[8] & 1u) != 0u && size > DESK_SETUP_AUDIT_FUZZ_HEADER) {
        size_t raw_len = size - DESK_SETUP_AUDIT_FUZZ_HEADER;
        if (raw_len > DESK_SETUP_AUDIT_FUZZ_RAW_MAX) raw_len = DESK_SETUP_AUDIT_FUZZ_RAW_MAX;
        memcpy(desk_setup_audit_fuzz_args_buffer, data + DESK_SETUP_AUDIT_FUZZ_HEADER, raw_len);
        desk_setup_audit_fuzz_args_buffer[raw_len] = '\0';
        args = desk_setup_audit_fuzz_args_buffer;
    } else {
        args = desk_setup_audit_fuzz_args_for(tool, data[7]);
    }
    desk_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .conn = 7u, .args = args};
    desk_setup_audit_fuzz_require(desk_setup_bench_ask(&desk_setup_audit_fuzz_bench, &call) != EVTEST_ARG);
}

static void desk_setup_audit_fuzz_run_envelope(const uint8_t *data) {
    static const unsigned char empty_object[2] = {0x7Bu, 0x7Du};
    call_request req = {
        .ticket = {.conn = 9u, .person = desk_setup_audit_fuzz_persons[data[5] % 6u],
                   .tool = desk_setup_audit_fuzz_tools[data[3] % 12u],
                   .caller = desk_setup_audit_fuzz_callers[data[4] % 4u], .reserved = 0u},
        .starts = 100u,
        .address = {.system = desk_setup_audit_fuzz_systems[data[6] % 4u],
                    .slot = desk_setup_audit_fuzz_slots[data[7] % 4u]},
        .args_bytes = 2u};
    (void)desk_setup_audit_ask_stored(&desk_setup_audit_fuzz_bench, &req, empty_object, 2u);
}

static void desk_setup_audit_fuzz_fold_added(const uint8_t *data) {
    people_added item = {.person = desk_setup_audit_fuzz_persons[data[2] % 6u],
                         .name_bytes = desk_setup_audit_fuzz_sizes[data[3] % 8u],
                         .email_bytes = desk_setup_audit_fuzz_sizes[data[4] % 8u]};
    uint32_t tail_len = desk_setup_audit_fuzz_tails[data[5] % 11u];
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = 8u + tail_len, .time_us = 100};
    memcpy(desk_setup_audit_fuzz_event_buffer, &item, sizeof item);
    if (tail_len > 0u) memset(desk_setup_audit_fuzz_event_buffer + 8u, 0x61, tail_len);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_email(const uint8_t *data) {
    people_email_set item = {.person = desk_setup_audit_fuzz_persons[data[2] % 6u],
                             .email_bytes = desk_setup_audit_fuzz_sizes[data[3] % 8u]};
    uint32_t tail_len = desk_setup_audit_fuzz_tails[data[5] % 11u];
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .len = 8u + tail_len, .time_us = 100};
    memcpy(desk_setup_audit_fuzz_event_buffer, &item, sizeof item);
    if (tail_len > 0u) memset(desk_setup_audit_fuzz_event_buffer + 8u, 0x61, tail_len);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_removed(const uint8_t *data) {
    people_removed item = {.person = desk_setup_audit_fuzz_persons[data[2] % 6u]};
    uint32_t length = desk_setup_audit_fuzz_removed_lengths[data[3] % 3u];
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = length, .time_us = 100};
    memcpy(desk_setup_audit_fuzz_event_buffer, &item, sizeof item);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_seeded(const uint8_t *data) {
    people_owners_seeded item = {
        .count = desk_setup_audit_fuzz_counts[data[2] % 4u],
        .email_1_bytes = desk_setup_audit_fuzz_byte_sizes[data[3] % 7u],
        .email_2_bytes = desk_setup_audit_fuzz_byte_sizes[data[4] % 7u],
        .email_3_bytes = desk_setup_audit_fuzz_byte_sizes[data[5] % 7u],
        .email_4_bytes = desk_setup_audit_fuzz_byte_sizes[data[6] % 7u]};
    uint32_t tail_len = desk_setup_audit_fuzz_tails[data[7] % 11u];
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = 8u + tail_len, .time_us = 100};
    item.reserved[0] = data[8] & 1u;
    memcpy(desk_setup_audit_fuzz_event_buffer, &item, sizeof item);
    if (tail_len > 0u) memset(desk_setup_audit_fuzz_event_buffer + 8u, 0x61, tail_len);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_audited(const uint8_t *data) {
    assist_setup_audited item = {
        .action = desk_setup_audit_fuzz_actions[data[2] % 5u],
        .caller = desk_setup_audit_fuzz_callers[data[3] % 4u],
        .setting_kind = desk_setup_audit_fuzz_settings[data[4] % 5u],
        .outcome = desk_setup_audit_fuzz_outcomes[data[5] % 4u],
        .reason = desk_setup_audit_fuzz_reasons[data[6] % 4u]};
    uint32_t length = desk_setup_audit_fuzz_audit_lengths[data[7] % 3u];
    ev_head head = {.kind = ASSIST_SETUP_AUDITED, .len = length, .time_us = 100};
    item.reserved[0] = data[8] & 1u;
    memcpy(desk_setup_audit_fuzz_event_buffer, &item, sizeof item);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_unknown(const uint8_t *data) {
    uint16_t kind = desk_setup_audit_fuzz_unknown_kinds[data[2] % 3u];
    uint32_t length = desk_setup_audit_fuzz_unknown_lengths[data[3] % 6u];
    ev_head head = {.kind = kind, .len = length, .time_us = 100};
    memset(desk_setup_audit_fuzz_event_buffer, 0x61, sizeof desk_setup_audit_fuzz_event_buffer);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, desk_setup_audit_fuzz_event_buffer);
}

static void desk_setup_audit_fuzz_fold_null(const uint8_t *data) {
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .time_us = 100};
    (void)data;
    memset(desk_setup_audit_fuzz_event_buffer, 0, 16u);
    (void)desk_setup_fold(NULL, &head, desk_setup_audit_fuzz_event_buffer);
    (void)desk_setup_fold(desk_setup_bench_owners(), NULL, desk_setup_audit_fuzz_event_buffer);
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, NULL);
    head.len = 0u;
    head.kind = 65535u;
    (void)desk_setup_fold(desk_setup_bench_owners(), &head, NULL);
}


static unsigned char *desk_setup_audit_fuzz_direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    uint32_t offset = desk_setup_audit_fuzz_direct_used;
    (void)out;
    (void)kind;
    if (!desk_setup_audit_fuzz_direct_allow) return NULL;
    if (offset > sizeof desk_setup_audit_fuzz_direct_data) return NULL;
    if (len > sizeof desk_setup_audit_fuzz_direct_data - offset) return NULL;
    desk_setup_audit_fuzz_direct_used = offset + len;
    return desk_setup_audit_fuzz_direct_data + offset;
}

static void desk_setup_audit_fuzz_direct_commit(ev_out *out) {
    (void)out;
}

static void *desk_setup_audit_fuzz_direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = desk_setup_audit_fuzz_direct_scratch_bytes;
    if (desk_setup_audit_fuzz_direct_scratch_null) return NULL;
    return &desk_setup_audit_fuzz_scratch_area;
}

static ev_view desk_setup_audit_fuzz_direct_view(const unsigned char *tail, uint32_t tail_bytes) {
    desk_setup_audit_fuzz_direct_reads[0] = (ev_view_read){
        .state = desk_setup_bench_owners(), .bytes = sizeof(desk_setup_state)};
    desk_setup_audit_fuzz_direct_reads[1] = (ev_view_read){
        .state = desk_setup_bench_ask_state(), .bytes = sizeof(desk_ask_state)};
    desk_setup_audit_fuzz_direct_reads[2] = (ev_view_read){
        .state = desk_setup_bench_jobs(), .bytes = sizeof(desk_jobs_state)};
    return (ev_view){.reads = desk_setup_audit_fuzz_direct_reads, .slots = NULL, .tail = tail,
                     .blob = NULL, .host = NULL, .read_count = 3u, .tail_bytes = tail_bytes,
                     .slot_count = 0u, .system = 7u, .base = 16384u, .reserved = 0u};
}

static void desk_setup_audit_fuzz_direct_flags(uint8_t mode) {
    desk_setup_audit_fuzz_direct_used = 0u;
    desk_setup_audit_fuzz_direct_allow = mode != 7u;
    desk_setup_audit_fuzz_direct_scratch_null = mode == 4u;
    desk_setup_audit_fuzz_direct_scratch_bytes = mode == 5u ? 1u : 65536u;
}

static const ev_out_ops desk_setup_audit_fuzz_direct_out_ops = {
    .reserve = desk_setup_audit_fuzz_direct_reserve,
    .commit = desk_setup_audit_fuzz_direct_commit,
    .scratch = desk_setup_audit_fuzz_direct_scratch,
};

static void desk_setup_audit_fuzz_direct_invoke(const call_request *req, const unsigned char *tail,
                                                uint32_t tail_bytes, uint8_t mode) {
    ev_out out = {.ops = &desk_setup_audit_fuzz_direct_out_ops, .host = NULL};
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    ev_view view = desk_setup_audit_fuzz_direct_view(tail, tail_bytes);
    memcpy(desk_setup_audit_fuzz_request_bytes, req, sizeof *req);
    if (mode == 6u) desk_setup_audit_fuzz_direct_reads[0].state = NULL;
    if (mode == 8u) {
        desk_setup_module.handlers[0].handle(NULL, &head, desk_setup_audit_fuzz_request_bytes, &out);
        return;
    }
    if (mode == 9u) {
        desk_setup_module.handlers[0].handle(&view, &head, desk_setup_audit_fuzz_request_bytes, NULL);
        return;
    }
    desk_setup_module.handlers[0].handle(&view, &head, desk_setup_audit_fuzz_request_bytes, &out);
}

static const char *desk_setup_audit_fuzz_direct_emit_args(const uint8_t *data, uint16_t *tool_out,
                                                           uint32_t *arg_len_out) {
    const char *args = desk_setup_audit_fuzz_direct_valid_args[data[10] % 4u];
    size_t length = strlen(args);
    *tool_out = desk_setup_audit_fuzz_emit_tools[data[10] % 4u];
    memcpy(arg_len_out, &length, sizeof *arg_len_out);
    return args;
}

static void desk_setup_audit_fuzz_direct_run(const uint8_t *data) {
    uint8_t mode = data[9] % 10u;
    uint16_t tool = 3u;
    const char *args = "{}";
    uint32_t arg_len = 2u;
    uint32_t tail_bytes = 2u;
    const unsigned char *tail;
    call_request req;
    if (mode == 7u) args = desk_setup_audit_fuzz_direct_emit_args(data, &tool, &arg_len);
    memcpy(desk_setup_audit_fuzz_direct_args, args, arg_len);
    desk_setup_audit_fuzz_direct_args[arg_len] = 0u;
    req = (call_request){.ticket = {.conn = 11u, .person = 1u, .tool = tool, .caller = 1u,
                                    .reserved = mode == 0u ? 1u : 0u},
                         .starts = 100u, .address = {.system = 7u, .slot = 4u}, .args_bytes = arg_len};
    if (mode == 1u) req.args_bytes = 65473u;
    tail = desk_setup_audit_fuzz_direct_args;
    if (mode == 2u) tail_bytes = arg_len + 1u;
    if (mode == 3u) {
        tail = NULL;
        tail_bytes = 0u;
        req.args_bytes = 0u;
    }
    desk_setup_audit_fuzz_direct_flags(mode);
    desk_setup_audit_fuzz_direct_invoke(&req, tail, tail_bytes, mode);
}

static void desk_setup_audit_fuzz_run_fold(const uint8_t *data) {
    switch (data[1] % 8u) {
        case 0u: desk_setup_audit_fuzz_fold_added(data); break;
        case 1u: desk_setup_audit_fuzz_fold_email(data); break;
        case 2u: desk_setup_audit_fuzz_fold_removed(data); break;
        case 3u: desk_setup_audit_fuzz_fold_seeded(data); break;
        case 4u: desk_setup_audit_fuzz_fold_audited(data); break;
        case 5u: desk_setup_audit_fuzz_fold_unknown(data); break;
        case 6u: desk_setup_audit_fuzz_fold_null(data); break;
        default: desk_setup_audit_fuzz_fold_unknown(data); break;
    }
}

static void desk_setup_audit_fuzz_check(void) {
    desk_setup_audit_fuzz_require(desk_setup_bench_records_valid(&desk_setup_audit_fuzz_bench));
    desk_setup_audit_fuzz_require(desk_setup_audit_output_total(&desk_setup_audit_fuzz_bench) <= 3u);
    desk_setup_audit_fuzz_require(
        desk_setup_bench_count(&desk_setup_audit_fuzz_bench, ASSIST_SETUP_AUDITED) <= 1u);
    desk_setup_audit_fuzz_require(
        desk_setup_bench_count(&desk_setup_audit_fuzz_bench, ASSIST_CALL_REPLY) <= 1u);
    desk_setup_audit_fuzz_require(desk_setup_owner_count(desk_setup_bench_owners()) <= 4u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!desk_setup_audit_fuzz_ready) {
        desk_setup_audit_fuzz_require(desk_setup_bench_open(&desk_setup_audit_fuzz_bench));
        desk_setup_audit_fuzz_ready = true;
    }
    if (size < DESK_SETUP_AUDIT_FUZZ_HEADER) return 0;
    desk_setup_bench_reset(&desk_setup_audit_fuzz_bench);
    desk_setup_audit_fuzz_seed(data);
    desk_setup_audit_fuzz_direct_run(data);
    desk_setup_audit_fuzz_run_envelope(data);
    desk_setup_audit_fuzz_run_call(data, size);
    desk_setup_audit_fuzz_check();
    desk_setup_audit_fuzz_run_fold(data);
    desk_setup_audit_fuzz_check();
    return 0;
}

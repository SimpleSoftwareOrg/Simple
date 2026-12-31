#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "manual_ask_audit_fuzz_cases.h"

static const uint8_t manual_ask_audit_fuzz_roles[] = {0u, 1u, 2u, 3u};
static const uint8_t manual_ask_audit_fuzz_enabled[] = {0u, 1u, 2u};
static const uint8_t manual_ask_audit_fuzz_channels[] = {0u, 1u, 6u, 16u, 17u};
static const uint8_t manual_ask_audit_fuzz_name_bytes[] = {0u, 3u, 32u, 33u};
static const uint32_t manual_ask_audit_fuzz_tail_lens[] = {0u, 2u, 3u, 32u, 33u};
static const uint8_t manual_ask_audit_fuzz_actions[] = {0u, 4u, 5u};
static const uint8_t manual_ask_audit_fuzz_outcomes[] = {0u, 1u, 4u, 5u};
static const uint8_t manual_ask_audit_fuzz_reason_codes[] = {0u, 15u, 16u};
static const uint8_t manual_ask_audit_fuzz_audit_callers[] = {0u, 1u, 3u, 4u};

static char manual_ask_audit_fuzz_direct_args_buf[ASSIST_URL_MAX + 256];
static const uint32_t manual_ask_audit_fuzz_fold_persons[] = {0u, 1u, 20u, 21u, 22u, 99u};

static uint8_t manual_ask_audit_fuzz_direct_pub[ASSIST_ID_BYTES];
static uint8_t manual_ask_audit_fuzz_direct_post[ASSIST_ID_BYTES];
static unsigned char manual_ask_audit_fuzz_buf[512];
static unsigned char manual_ask_audit_fuzz_request[sizeof(call_request)];
static ev_view_read manual_ask_audit_fuzz_reads[4];
static manual_ask_scratch manual_ask_audit_fuzz_scratch;
static uint32_t manual_ask_audit_fuzz_direct_used;
static uint32_t manual_ask_audit_fuzz_direct_reserves;
static uint32_t manual_ask_audit_fuzz_direct_events;
static uint32_t manual_ask_audit_fuzz_direct_fail_at;
static bool manual_ask_audit_fuzz_direct_allow;
static bool manual_ask_audit_fuzz_direct_scratch_null;
static uint32_t manual_ask_audit_fuzz_direct_scratch_bytes;
static unsigned char manual_ask_audit_fuzz_direct_data[2048];

static unsigned char *manual_ask_audit_fuzz_direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    uint32_t offset = manual_ask_audit_fuzz_direct_used;
    (void)out;
    manual_ask_audit_fuzz_direct_reserves += 1u;
    if (!manual_ask_audit_fuzz_direct_allow) return NULL;
    if (manual_ask_audit_fuzz_direct_fail_at != 0u &&
        manual_ask_audit_fuzz_direct_reserves == manual_ask_audit_fuzz_direct_fail_at) return NULL;
    if (manual_ask_audit_fuzz_direct_events >= 8u) return NULL;
    if (offset > sizeof manual_ask_audit_fuzz_direct_data) return NULL;
    if (len > sizeof manual_ask_audit_fuzz_direct_data - offset) return NULL;
    manual_ask_audit_fuzz_direct_used = offset + len;
    (void)kind;
    return manual_ask_audit_fuzz_direct_data + offset;
}

static void manual_ask_audit_fuzz_direct_commit(ev_out *out) {
    (void)out;
    manual_ask_audit_fuzz_direct_events += 1u;
}

static void *manual_ask_audit_fuzz_direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = manual_ask_audit_fuzz_direct_scratch_bytes;
    if (manual_ask_audit_fuzz_direct_scratch_null) return NULL;
    return &manual_ask_audit_fuzz_scratch;
}

static ev_view manual_ask_audit_fuzz_direct_view(const unsigned char *tail, uint32_t tail_bytes) {
    manual_ask_audit_fuzz_reads[0] = (ev_view_read){
        .state = manual_ask_bench_state(), .bytes = (uint32_t)sizeof(manual_ask_state)};
    manual_ask_audit_fuzz_reads[1] = (ev_view_read){
        .state = manual_ask_bench_manual(), .bytes = (uint32_t)sizeof(manual_state)};
    manual_ask_audit_fuzz_reads[2] = (ev_view_read){
        .state = manual_ask_bench_owners(), .bytes = (uint32_t)sizeof(desk_setup_state)};
    manual_ask_audit_fuzz_reads[3] = (ev_view_read){
        .state = manual_ask_bench_content(), .bytes = (uint32_t)sizeof(posting_content_state)};
    return (ev_view){.reads = manual_ask_audit_fuzz_reads, .slots = NULL, .tail = tail,
                     .blob = NULL, .host = NULL, .read_count = 4u, .tail_bytes = tail_bytes,
                     .slot_count = 0u, .system = 7u, .base = ASSIST_SCOPE * EV_SCOPE_KINDS, .reserved = 0u};
}

static call_request manual_ask_audit_fuzz_direct_request(uint16_t tool) {
    return (call_request){.ticket = {.conn = 7u, .person = MANUAL_ASK_BENCH_EDITOR, .tool = tool,
                                     .caller = CALL_CALLER_PERSON},
                          .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE}, .args_bytes = 2u};
}

static void manual_ask_audit_fuzz_force_editor(void) {
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
}

static void manual_ask_audit_fuzz_fresh_pack(void) {
    manual_ask_bench_pack_spec spec = {.num = 77u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000200, .text = "Fuzz body", .site_name = "board"};
    (void)manual_ask_bench_seed_pack(&spec, manual_ask_audit_fuzz_direct_pub, manual_ask_audit_fuzz_direct_post);
}

static void manual_ask_audit_fuzz_cases_require(bool holds) {
    if (!holds) abort();
}

static void manual_ask_audit_fuzz_direct_reset_flags(void) {
    manual_ask_audit_fuzz_direct_used = 0u;
    manual_ask_audit_fuzz_direct_reserves = 0u;
    manual_ask_audit_fuzz_direct_events = 0u;
    manual_ask_audit_fuzz_direct_fail_at = 0u;
    manual_ask_audit_fuzz_direct_allow = true;
    manual_ask_audit_fuzz_direct_scratch_null = false;
    manual_ask_audit_fuzz_direct_scratch_bytes = (uint32_t)sizeof manual_ask_audit_fuzz_scratch;
}

static const char *manual_ask_audit_fuzz_direct_fresh_args(uint8_t mode, uint16_t *tool, uint32_t *len_out) {
    char hex[33];
    manual_ask_audit_fuzz_fresh_pack();
    manual_ask_bench_hex(manual_ask_audit_fuzz_direct_pub, ASSIST_ID_BYTES, hex);
    if (mode <= 20u) {
        *tool = 9u;
        (void)snprintf(manual_ask_audit_fuzz_direct_args_buf, sizeof manual_ask_audit_fuzz_direct_args_buf,
                       "{\"pub_id\":\"%s\"}", hex);
    } else if (mode == 21u) {
        *tool = 10u;
        (void)snprintf(manual_ask_audit_fuzz_direct_args_buf, sizeof manual_ask_audit_fuzz_direct_args_buf,
                       "{\"pub_id\":\"%s\",\"url\":\"https://board.example/d\","
                       "\"checklist_checked\":true}", hex);
    } else {
        *tool = 11u;
        (void)snprintf(manual_ask_audit_fuzz_direct_args_buf, sizeof manual_ask_audit_fuzz_direct_args_buf,
                       "{\"pub_id\":\"%s\",\"close_reason\":2}", hex);
    }
    *len_out = (uint32_t)strlen(manual_ask_audit_fuzz_direct_args_buf);
    return manual_ask_audit_fuzz_direct_args_buf;
}

static void manual_ask_audit_fuzz_direct_adjust(uint8_t mode, call_request *req) {
    if (mode == 4u) req->ticket.reserved = 1u;
    if (mode == 5u) req->args_bytes = 65473u;
    if (mode == 6u) req->ticket.tool = 160u;
    if (mode == 7u) req->ticket.caller = 0u;
    if (mode == 8u) req->ticket.caller = 4u;
    if (mode == 9u) req->address.system = 0u;
    if (mode == 10u) req->address.system = 17u;
    if (mode == 11u) req->address.slot = ASSIST_SCOPE + 1u;
}

static void manual_ask_audit_fuzz_direct_runtime(uint8_t mode) {
    if (mode == 12u) manual_ask_audit_fuzz_direct_scratch_null = true;
    if (mode == 13u) manual_ask_audit_fuzz_direct_scratch_bytes = 1u;
    if (mode == 18u) manual_ask_audit_fuzz_direct_allow = false;
    if (mode == 19u || mode == 21u || mode == 22u) manual_ask_audit_fuzz_direct_fail_at = 1u;
    if (mode == 20u) manual_ask_audit_fuzz_direct_fail_at = 2u;
    if (mode == 23u) manual_ask_audit_fuzz_direct_fail_at = 2u;
}

static void manual_ask_audit_fuzz_direct_tail(uint8_t mode, call_request *req,
                                               const unsigned char **tail_out, uint32_t *bytes_out) {
    if (mode == 15u) req->args_bytes = 3u;
    if (mode == 16u) {
        *tail_out = NULL;
        *bytes_out = 0u;
        req->args_bytes = 0u;
    }
    if (mode == 17u) {
        *tail_out = (const unsigned char *)"{";
        *bytes_out = 1u;
        req->args_bytes = 1u;
    }
}

static void manual_ask_audit_fuzz_direct_invoke(uint8_t mode, const ev_view *view, const ev_head *head,
                                                ev_out *out) {
    if (mode == 1u) {
        manual_ask_module.handlers[0].handle(NULL, head, manual_ask_audit_fuzz_request, out);
    } else if (mode == 2u) {
        manual_ask_module.handlers[0].handle(view, NULL, manual_ask_audit_fuzz_request, out);
    } else if (mode == 3u) {
        manual_ask_module.handlers[0].handle(view, head, manual_ask_audit_fuzz_request, NULL);
    } else {
        manual_ask_module.handlers[0].handle(view, head, manual_ask_audit_fuzz_request, out);
    }
}

static const ev_out_ops manual_ask_audit_fuzz_direct_out_ops = {
    .reserve = manual_ask_audit_fuzz_direct_reserve,
    .commit = manual_ask_audit_fuzz_direct_commit,
    .scratch = manual_ask_audit_fuzz_direct_scratch,
};

void manual_ask_audit_fuzz_cases_run_direct(const uint8_t *data) {
    uint8_t mode = data[14] % 24u;
    call_request req = manual_ask_audit_fuzz_direct_request(8u);
    const unsigned char *tail = (const unsigned char *)"{}";
    uint32_t tail_bytes = 2u;
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u,
                    .time_us = (int64_t)MANUAL_ASK_BENCH_START_UTC * 1000000};
    ev_out out = {.ops = &manual_ask_audit_fuzz_direct_out_ops, .host = NULL};
    ev_view view;
    manual_ask_audit_fuzz_direct_reset_flags();
    manual_ask_audit_fuzz_direct_adjust(mode, &req);
    if (mode >= 15u && mode <= 23u) manual_ask_audit_fuzz_force_editor();
    if (mode >= 19u && mode <= 22u) {
        uint16_t fresh_tool = 9u;
        tail = (const unsigned char *)manual_ask_audit_fuzz_direct_fresh_args(mode, &fresh_tool, &tail_bytes);
        req.ticket.tool = fresh_tool;
        req.args_bytes = tail_bytes;
    }
    manual_ask_audit_fuzz_direct_tail(mode, &req, &tail, &tail_bytes);
    manual_ask_audit_fuzz_direct_runtime(mode);
    view = manual_ask_audit_fuzz_direct_view(tail, tail_bytes);
    if (mode == 14u) manual_ask_audit_fuzz_reads[data[15] % 4u].state = NULL;
    memcpy(manual_ask_audit_fuzz_request, &req, sizeof req);
    manual_ask_audit_fuzz_direct_invoke(mode, &view, &head, &out);
}

static void manual_ask_audit_fuzz_fold_editor(const uint8_t *data) {
    editorial_posting_editor_set item = {.person = manual_ask_audit_fuzz_fold_persons[data[15] % 6u],
                                         .role = manual_ask_audit_fuzz_roles[data[16] % 4u]};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = (uint32_t)sizeof item, .time_us = 100};
    item.reserved[0] = data[17] & 1u;
    if ((data[18] & 1u) != 0u) head.len -= 1u;
    memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_approver(const uint8_t *data) {
    editorial_posting_approver_set item = {.person = manual_ask_audit_fuzz_fold_persons[data[15] % 6u],
                                           .enabled = manual_ask_audit_fuzz_enabled[data[16] % 3u]};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = (uint32_t)sizeof item, .time_us = 100};
    item.reserved[0] = data[17] & 1u;
    if ((data[18] & 1u) != 0u) head.len += 1u;
    memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_channel_set(const uint8_t *data) {
    editorial_channel_set item = {.channel = manual_ask_audit_fuzz_channels[data[15] % 5u],
                                  .name_bytes = manual_ask_audit_fuzz_name_bytes[data[16] % 4u]};
    uint32_t tail_len = manual_ask_audit_fuzz_tail_lens[data[17] % 5u];
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)sizeof item + tail_len, .time_us = 100};
    memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
    if (tail_len > 0u) memset(manual_ask_audit_fuzz_buf + sizeof item, 'c', tail_len);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_channel_desc(const uint8_t *data) {
    editorial_channel_desc item = {.channel = manual_ask_audit_fuzz_channels[data[15] % 5u],
                                   .name_bytes = manual_ask_audit_fuzz_name_bytes[data[16] % 4u]};
    uint32_t tail_len = manual_ask_audit_fuzz_tail_lens[data[17] % 5u];
    ev_head head = {.kind = EDITORIAL_CHANNEL_DESC, .len = (uint32_t)sizeof item + tail_len, .time_us = 100};
    memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
    if (tail_len > 0u) memset(manual_ask_audit_fuzz_buf + sizeof item, 'd', tail_len);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_audited(const uint8_t *data) {
    assist_manual_audited item = {.call_conn = 9u, .person = 5u,
                                  .action = manual_ask_audit_fuzz_actions[data[15] % 3u],
                                  .caller = manual_ask_audit_fuzz_audit_callers[data[16] % 4u],
                                  .outcome = manual_ask_audit_fuzz_outcomes[data[17] % 4u],
                                  .reason = manual_ask_audit_fuzz_reason_codes[data[18] % 3u]};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = (uint32_t)sizeof item, .time_us = 100};
    if ((data[19] & 1u) != 0u) item.caller = 4u;
    if ((data[19] & 2u) != 0u) head.len -= 1u;
    memset(item.pub_id, data[20] | 1u, sizeof item.pub_id);
    memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_cap_editors(void) {
    for (uint32_t idx = 1u; idx <= 129u; idx++) {
        editorial_posting_editor_set item = {.person = idx, .role = 2u};
        ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = (uint32_t)sizeof item, .time_us = 100};
        (void)manual_ask_fold(manual_ask_bench_state(), &head, &item);
    }
}

static void manual_ask_audit_fuzz_fold_cap_approvers(void) {
    for (uint32_t idx = 1u; idx <= 65u; idx++) {
        editorial_posting_approver_set item = {.person = idx, .enabled = 1u};
        ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = (uint32_t)sizeof item, .time_us = 100};
        (void)manual_ask_fold(manual_ask_bench_state(), &head, &item);
    }
}

static void manual_ask_audit_fuzz_fold_cap_sites(void) {
    for (uint8_t channel = 1u; channel <= 17u; channel++) {
        editorial_channel_set item = {.channel = channel, .name_bytes = 3u};
        ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)sizeof item + 3u, .time_us = 100};
        memcpy(manual_ask_audit_fuzz_buf, &item, sizeof item);
        memcpy(manual_ask_audit_fuzz_buf + sizeof item, "top", 3u);
        (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
    }
}

static void manual_ask_audit_fuzz_fold_cap_audits(void) {
    for (uint32_t idx = 1u; idx <= 65u; idx++) {
        assist_manual_audited item = {.call_conn = 9u, .person = 5u, .action = 0u, .caller = 1u,
                                      .outcome = 1u, .reason = 0u};
        ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = (uint32_t)sizeof item, .time_us = 100};
        memset(item.pub_id, (int)(idx | 1u), sizeof item.pub_id);
        (void)manual_ask_fold(manual_ask_bench_state(), &head, &item);
    }
}

static void manual_ask_audit_fuzz_fold_unknown(const uint8_t *data) {
    ev_head head = {.kind = (uint16_t)(65000u + (data[15] % 500u)),
                    .len = (uint32_t)(data[16] % 33u), .time_us = 100};
    memset(manual_ask_audit_fuzz_buf, 0x61, sizeof manual_ask_audit_fuzz_buf);
    (void)manual_ask_fold(manual_ask_bench_state(), &head, manual_ask_audit_fuzz_buf);
}

static void manual_ask_audit_fuzz_fold_mode(const uint8_t *data, uint8_t mode) {
    if (mode == 0u) manual_ask_audit_fuzz_fold_editor(data);
    if (mode == 1u) manual_ask_audit_fuzz_fold_approver(data);
    if (mode == 2u) manual_ask_audit_fuzz_fold_channel_set(data);
    if (mode == 3u) manual_ask_audit_fuzz_fold_channel_desc(data);
    if (mode == 4u) manual_ask_audit_fuzz_fold_audited(data);
    if (mode == 5u) manual_ask_audit_fuzz_fold_unknown(data);
    if (mode == 6u) {
        ev_head head = {.kind = 65535u, .len = 8u, .time_us = 100};
        (void)manual_ask_fold(NULL, &head, manual_ask_audit_fuzz_buf);
        (void)manual_ask_fold(manual_ask_bench_state(), NULL, manual_ask_audit_fuzz_buf);
        (void)manual_ask_fold(manual_ask_bench_state(), &head, NULL);
    }
}

static void manual_ask_audit_fuzz_fold_cap(const uint8_t *data) {
    if (data[19] % 4u == 0u) {
        manual_ask_audit_fuzz_fold_cap_editors();
    } else if (data[19] % 4u == 1u) {
        manual_ask_audit_fuzz_fold_cap_approvers();
    } else if (data[19] % 4u == 2u) {
        manual_ask_audit_fuzz_fold_cap_sites();
    } else {
        manual_ask_audit_fuzz_fold_cap_audits();
    }
}

void manual_ask_audit_fuzz_cases_run_fold(manual_ask_bench *bench, const uint8_t *data) {
    uint8_t mode = data[18] % 10u;
    manual_ask_bench_reset_facts(bench);
    if (mode < 7u) manual_ask_audit_fuzz_fold_mode(data, mode);
    if (mode >= 7u) manual_ask_audit_fuzz_fold_cap(data);
    manual_ask_audit_fuzz_cases_require(
        manual_ask_bench_state()->audit_count <= MANUAL_ASK_AUDIT_CAP);
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "manual_ask_audit_fuzz_cases.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

enum {
    MANUAL_ASK_AUDIT_FUZZ_HEADER = 32,
    MANUAL_ASK_AUDIT_FUZZ_RAW_MAX = 512
};

static manual_ask_bench manual_ask_audit_fuzz_bench;
static bool manual_ask_audit_fuzz_ready;
static bool manual_ask_audit_fuzz_pack_seeded;
static uint8_t manual_ask_audit_fuzz_pub[ASSIST_ID_BYTES];
static uint8_t manual_ask_audit_fuzz_post[ASSIST_ID_BYTES];
static char manual_ask_audit_fuzz_args[ASSIST_URL_MAX + 256];
static char manual_ask_audit_fuzz_raw[MANUAL_ASK_AUDIT_FUZZ_RAW_MAX + 1];
static char manual_ask_audit_fuzz_long_url[ASSIST_URL_MAX + 2];

static const char *const manual_ask_audit_fuzz_list_args[] = {
    "{}", "{\"offset\":0}", "{\"offset\":6144}", "{\"offset\":6145}", "{\"offset\":-1}",
    "{\"limit\":0}", "{\"limit\":1}", "{\"limit\":16}", "{\"limit\":17}",
    "{\"offset\":\"0\"}", "{\"limit\":\"16\"}", "{\"offset\":0,\"offset\":1}",
    "{\"limit\":1,\"limit\":2}", "{\"other\":1}", "{\"offset\":", "[]"
};

static const char *const manual_ask_audit_fuzz_pack_args[] = {
    "{}", "{\"pub_id\":7}", "{\"pub_id\":\"\"}", "{\"pub_id\":\"1111111111111111111111111111111\"}",
    "{\"pub_id\":\"111111111111111111111111111111111\"}",
    "{\"pub_id\":\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"}",
    "{\"pub_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
    "{\"pub_id\":\"00000000000000000000000000000000\"}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"other\":1}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"pub_id\":\"22222222222222222222222222222222\"}",
    "{\"pub_id\":", "null", "{\"pub_id\":\"11111111111111111111111111111111\"}"
};

static const char *const manual_ask_audit_fuzz_posted_args[] = {
    "{\"url\":\"https://board.example/p\"}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"checklist_checked\":true}",
    "{\"pub_id\":7,\"url\":\"https://board.example/p\"}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":7}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://board.example/p\","
    "\"checklist_checked\":1}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://board.example/p\","
    "\"checklist_checked\":false}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://board.example/p\",\"other\":1}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"url\":\"https://a.example/1\","
    "\"url\":\"https://a.example/2\"}",
    "{\"pub_id\":", "[]"
};

static const char *const manual_ask_audit_fuzz_skip_args[] = {
    "{\"close_reason\":2}", "{\"pub_id\":\"11111111111111111111111111111111\"}",
    "{\"pub_id\":7,\"close_reason\":2}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":\"2\"}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":0}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":6}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":-1}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":2,\"other\":1}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":1,\"close_reason\":2}",
    "{\"pub_id\":\"11111111111111111111111111111111\",\"close_reason\":2}",
    "{\"pub_id\":", "null"
};

static const char *const manual_ask_audit_fuzz_urls[] = {
    "https://board.example/p", "http://board.example/p", "https://", "https:///board",
    "https://board example/p", "https://board.example/a\\u0001b",
    "https://board.example/a\\u007fb", "https://user@board.example/p", "x", ""
};

static const char *const manual_ask_audit_fuzz_reasons[] = {"0", "1", "2", "5", "6", "-1", "\"2\""};

static const uint16_t manual_ask_audit_fuzz_tools[] = {7u, 8u, 9u, 10u, 11u, 12u};
static const uint8_t manual_ask_audit_fuzz_callers[] = {1u, 2u, 3u};
static const uint32_t manual_ask_audit_fuzz_person_ids[] = {0u, 1u, 20u, 21u, 22u, 99u};
static const int64_t manual_ask_audit_fuzz_nows[] = {MANUAL_ASK_BENCH_START_UTC, 0, -1};

static void manual_ask_audit_fuzz_require(bool holds) {
    if (!holds) abort();
}

static const char *manual_ask_audit_fuzz_choose(const char *const *table, size_t count, uint8_t selector) {
    return table[(size_t)selector % count];
}

static void manual_ask_audit_fuzz_seed_access(const uint8_t *data) {
    if ((data[0] & 1u) != 0u) {
        manual_ask_bench_seed_owner(MANUAL_ASK_BENCH_OWNER, "owner@venue-example.test");
    }
    if ((data[0] & 2u) != 0u) {
        manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, (data[1] & 4u) != 0u ? 1u : 2u);
    }
    if ((data[0] & 4u) != 0u) manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_READER, 1u);
    if ((data[0] & 8u) != 0u) {
        manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, (data[1] & 8u) != 0u ? 0u : 1u);
    }
    if ((data[0] & 16u) != 0u) (void)manual_ask_audit_seed_person_only(5u, "staff@venue-example.test");
}

static void manual_ask_audit_fuzz_seed_pack(const uint8_t *data) {
    manual_ask_bench_pack_spec spec = {.num = 1u, .channel = 6u,
                                       .approved = (data[1] & 1u) != 0u ? 1u : 0u,
                                       .due_utc = 1800000200,
                                       .text = (data[1] & 2u) != 0u ? "Fuzz body" : "",
                                       .site_name = "board"};
    manual_ask_audit_fuzz_pack_seeded = false;
    if ((data[0] & 32u) != 0u &&
        manual_ask_bench_seed_pack(&spec, manual_ask_audit_fuzz_pub, manual_ask_audit_fuzz_post)) {
        manual_ask_audit_fuzz_pack_seeded = true;
    }
    if (manual_ask_audit_fuzz_pack_seeded && (data[0] & 64u) != 0u) {
        (void)manual_ask_audit_seed_link(manual_ask_audit_fuzz_pub, 6u, "https://board.example/1");
    }
    if (manual_ask_audit_fuzz_pack_seeded && (data[0] & 128u) != 0u) {
        (void)manual_ask_audit_seed_closed(manual_ask_audit_fuzz_pub, 6u, 1u + (uint8_t)(data[1] % 5u));
    }
}

static void manual_ask_audit_fuzz_seed(const uint8_t *data) {
    manual_ask_audit_fuzz_seed_access(data);
    manual_ask_audit_fuzz_seed_pack(data);
}

static posting_content_pub *manual_ask_audit_fuzz_find_pub(const uint8_t pub_id[ASSIST_ID_BYTES]) {
    posting_content_state *content = manual_ask_bench_content();
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (content->pubs[idx].used != 0u && memcmp(content->pubs[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            return &content->pubs[idx];
        }
    }
    return NULL;
}

static uint32_t manual_ask_audit_fuzz_open_slot(void) {
    manual_state *manual = manual_ask_bench_manual();
    for (uint32_t slot = 0u; slot < MANUAL_OPEN_CAP; slot++) {
        if (manual->open_packs[slot].state == MANUAL_PACK_OPEN &&
            memcmp(manual->open_packs[slot].pub_id, manual_ask_audit_fuzz_pub, ASSIST_ID_BYTES) == 0) {
            return slot;
        }
    }
    return MANUAL_OPEN_CAP;
}

static void manual_ask_audit_fuzz_corrupt(uint8_t selector) {
    manual_state *manual = manual_ask_bench_manual();
    posting_content_pub *pub = manual_ask_audit_fuzz_find_pub(manual_ask_audit_fuzz_pub);
    uint32_t slot;
    if (!manual_ask_audit_fuzz_pack_seeded || selector == 0u) return;
    slot = manual_ask_audit_fuzz_open_slot();
    if (slot >= MANUAL_OPEN_CAP) return;
    switch (selector) {
        case 1u:
            manual->open_packs[slot].revision = 2u;
            break;
        case 2u:
            manual->open_packs[slot].post_id[0] ^= 0xFFu;
            break;
        case 3u:
            manual->open_packs[slot].approval_hash[0] ^= 0xFFu;
            break;
        case 4u:
            if (pub != NULL) pub->used = 0u;
            break;
        default:
            manual->open_packs[slot].post_id[0] ^= 0xFFu;
            manual->open_packs[slot].approval_hash[0] ^= 0xFFu;
            break;
    }
}

static void manual_ask_audit_fuzz_fill_long_url(size_t len) {
    static const char prefix[] = "https://board.example/";
    size_t prefix_len = sizeof prefix - 1u;
    memcpy(manual_ask_audit_fuzz_long_url, prefix, prefix_len);
    memset(manual_ask_audit_fuzz_long_url + prefix_len, 'a', len - prefix_len);
    manual_ask_audit_fuzz_long_url[len] = '\0';
}

static const char *manual_ask_audit_fuzz_url_for(const uint8_t *data) {
    if ((data[11] & 2u) != 0u) {
        manual_ask_audit_fuzz_fill_long_url((data[11] & 4u) != 0u ? 513u : 512u);
        return manual_ask_audit_fuzz_long_url;
    }
    return manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_urls,
        sizeof manual_ask_audit_fuzz_urls / sizeof manual_ask_audit_fuzz_urls[0], data[12]);
}

static const char *manual_ask_audit_fuzz_build_posted(const uint8_t *data) {
    char hex[33];
    const char *url = manual_ask_audit_fuzz_url_for(data);
    const char *checked = NULL;
    manual_ask_bench_hex(manual_ask_audit_fuzz_pub, ASSIST_ID_BYTES, hex);
    if (data[13] % 3u == 0u) checked = "true";
    if (data[13] % 3u == 1u) checked = "false";
    if (checked == NULL) {
        (void)snprintf(manual_ask_audit_fuzz_args, sizeof manual_ask_audit_fuzz_args,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\"}", hex, url);
    } else {
        (void)snprintf(manual_ask_audit_fuzz_args, sizeof manual_ask_audit_fuzz_args,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\",\"checklist_checked\":%s}", hex, url, checked);
    }
    return manual_ask_audit_fuzz_args;
}

static const char *manual_ask_audit_fuzz_build_skip(const uint8_t *data) {
    char hex[33];
    const char *reason = manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_reasons,
        sizeof manual_ask_audit_fuzz_reasons / sizeof manual_ask_audit_fuzz_reasons[0], data[12]);
    manual_ask_bench_hex(manual_ask_audit_fuzz_pub, ASSIST_ID_BYTES, hex);
    (void)snprintf(manual_ask_audit_fuzz_args, sizeof manual_ask_audit_fuzz_args,
                   "{\"pub_id\":\"%s\",\"close_reason\":%s}", hex, reason);
    return manual_ask_audit_fuzz_args;
}

static const char *manual_ask_audit_fuzz_build_pack(void) {
    char hex[33];
    manual_ask_bench_hex(manual_ask_audit_fuzz_pub, ASSIST_ID_BYTES, hex);
    (void)snprintf(manual_ask_audit_fuzz_args, sizeof manual_ask_audit_fuzz_args,
                   "{\"pub_id\":\"%s\"}", hex);
    return manual_ask_audit_fuzz_args;
}

static const char *manual_ask_audit_fuzz_args_list(const uint8_t *data) {
    return manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_list_args,
        sizeof manual_ask_audit_fuzz_list_args / sizeof manual_ask_audit_fuzz_list_args[0], data[10]);
}

static const char *manual_ask_audit_fuzz_args_pack(const uint8_t *data) {
    if (manual_ask_audit_fuzz_pack_seeded && (data[11] & 1u) != 0u) return manual_ask_audit_fuzz_build_pack();
    return manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_pack_args,
        sizeof manual_ask_audit_fuzz_pack_args / sizeof manual_ask_audit_fuzz_pack_args[0], data[10]);
}

static const char *manual_ask_audit_fuzz_args_posted(const uint8_t *data) {
    if (manual_ask_audit_fuzz_pack_seeded && (data[11] & 1u) != 0u) return manual_ask_audit_fuzz_build_posted(data);
    return manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_posted_args,
        sizeof manual_ask_audit_fuzz_posted_args / sizeof manual_ask_audit_fuzz_posted_args[0], data[10]);
}

static const char *manual_ask_audit_fuzz_args_skip(const uint8_t *data) {
    if (manual_ask_audit_fuzz_pack_seeded && (data[11] & 1u) != 0u) return manual_ask_audit_fuzz_build_skip(data);
    return manual_ask_audit_fuzz_choose(manual_ask_audit_fuzz_skip_args,
        sizeof manual_ask_audit_fuzz_skip_args / sizeof manual_ask_audit_fuzz_skip_args[0], data[10]);
}

static const char *manual_ask_audit_fuzz_args_for(const uint8_t *data, uint16_t tool) {
    if (tool == 8u) return manual_ask_audit_fuzz_args_list(data);
    if (tool == 9u) return manual_ask_audit_fuzz_args_pack(data);
    if (tool == 10u) return manual_ask_audit_fuzz_args_posted(data);
    if (tool == 11u) return manual_ask_audit_fuzz_args_skip(data);
    return "{}";
}

static void manual_ask_audit_fuzz_run_call(const uint8_t *data, size_t size) {
    uint16_t tool = manual_ask_audit_fuzz_tools[data[2] % 6u];
    uint32_t raw_len = size > MANUAL_ASK_AUDIT_FUZZ_HEADER ? (uint32_t)(size - MANUAL_ASK_AUDIT_FUZZ_HEADER) : 0u;
    call_request req = {.ticket = {.conn = 7u,
                                   .person = manual_ask_audit_fuzz_person_ids[data[4] % 6u],
                                   .tool = tool,
                                   .caller = manual_ask_audit_fuzz_callers[data[3] % 3u]},
                        .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE}};
    core_str_t tail;
    if (raw_len > MANUAL_ASK_AUDIT_FUZZ_RAW_MAX) raw_len = MANUAL_ASK_AUDIT_FUZZ_RAW_MAX;
    if ((data[9] & 1u) != 0u) {
        if (raw_len > 0u) memcpy(manual_ask_audit_fuzz_raw, data + MANUAL_ASK_AUDIT_FUZZ_HEADER, raw_len);
        tail = (core_str_t){manual_ask_audit_fuzz_raw, raw_len};
    } else {
        const char *args = manual_ask_audit_fuzz_args_for(data, tool);
        raw_len = (uint32_t)strlen(args);
        tail = (core_str_t){args, raw_len};
    }
    req.args_bytes = raw_len;
    manual_ask_audit_fuzz_require(
        manual_ask_bench_ask_raw(&manual_ask_audit_fuzz_bench, &req, tail,
                                 manual_ask_audit_fuzz_nows[data[5] % 3u]) == EVTEST_OK);
    manual_ask_audit_fuzz_require(manual_ask_bench_records_valid(&manual_ask_audit_fuzz_bench));
    manual_ask_audit_fuzz_require(manual_ask_audit_total(manual_ask_bench_state()) <= 64u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!manual_ask_audit_fuzz_ready) {
        manual_ask_audit_fuzz_require(manual_ask_bench_open(&manual_ask_audit_fuzz_bench));
        manual_ask_audit_fuzz_ready = true;
    }
    if (size < MANUAL_ASK_AUDIT_FUZZ_HEADER) return 0;
    manual_ask_bench_reset_facts(&manual_ask_audit_fuzz_bench);
    manual_ask_audit_fuzz_seed(data);
    manual_ask_audit_fuzz_corrupt((uint8_t)(data[12] % 6u));
    manual_ask_audit_fuzz_cases_run_direct(data);
    manual_ask_audit_fuzz_require(manual_ask_audit_total(manual_ask_bench_state()) <= 64u);
    manual_ask_audit_fuzz_run_call(data, size);
    manual_ask_audit_fuzz_cases_run_fold(&manual_ask_audit_fuzz_bench, data);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "posting_ask_bench.h"

enum { POSTING_ASK_AUDIT_FUZZ_JSON_BYTES = 16384, POSTING_ASK_AUDIT_FUZZ_NOTE_MAX = 514 };

typedef struct posting_ask_audit_fuzz_ctx {
    posting_ask_bench *bench;
    const uint8_t *data;
    size_t size;
    uint8_t flags;
    uint32_t person;
    uint16_t tool;
    uint32_t blob_len;
    char post_hex[33];
    char hash_hex[65];
    char blob_hex[65];
} posting_ask_audit_fuzz_ctx;

static posting_ask_audit_fuzz_ctx posting_ask_audit_fuzz;
static char posting_ask_audit_fuzz_json[POSTING_ASK_AUDIT_FUZZ_JSON_BYTES];
static char posting_ask_audit_fuzz_long_text[8180];
static char posting_ask_audit_fuzz_inline_long[8194];
static char posting_ask_audit_fuzz_note[POSTING_ASK_AUDIT_FUZZ_NOTE_MAX];
static bool posting_ask_audit_fuzz_long_ready;
static bool posting_ask_audit_fuzz_note_ready;
static const char POSTING_ASK_AUDIT_FUZZ_WRONG_HASH[] =
    "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc";
static const char POSTING_ASK_AUDIT_FUZZ_UNKNOWN_HASH[] =
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
static const uint16_t POSTING_ASK_AUDIT_FUZZ_TOOLS[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 19u, 20u, 21u, 23u};

static uint8_t posting_ask_audit_fuzz_byte(size_t offset) {
    return offset < posting_ask_audit_fuzz.size ? posting_ask_audit_fuzz.data[offset] : 0u;
}

static void posting_ask_audit_fuzz_long_init(void) {
    if (posting_ask_audit_fuzz_long_ready) return;
    memset(posting_ask_audit_fuzz_long_text, 'a', 8177u);
    posting_ask_audit_fuzz_long_text[8177] = '\0';
    posting_ask_audit_fuzz_long_ready = true;
}

static void posting_ask_audit_fuzz_note_init(void) {
    if (posting_ask_audit_fuzz_note_ready) return;
    memset(posting_ask_audit_fuzz_note, 'n', sizeof posting_ask_audit_fuzz_note);
    posting_ask_audit_fuzz_note_ready = true;
}

static const char *posting_ask_audit_fuzz_text(void) {
    if ((posting_ask_audit_fuzz.flags & 0x10u) != 0u) {
        posting_ask_audit_fuzz_long_init();
        return posting_ask_audit_fuzz_long_text;
    }
    if ((posting_ask_audit_fuzz.flags & 0x20u) != 0u) return "desk \xE2\x80\xAE body";
    if ((posting_ask_audit_fuzz.flags & 0x40u) != 0u) return "bad \xFF byte";
    if ((posting_ask_audit_fuzz.flags & 0x02u) != 0u) return "price 25 EUR";
    return "fuzz text";
}

static void posting_ask_audit_fuzz_set_access(void) {
    editorial_posting_editor_set editor = {.person = posting_ask_audit_fuzz.person, .role = POSTING_ROLE_EDITOR};
    editorial_posting_approver_set approver = {.person = posting_ask_audit_fuzz.person, .enabled = 1u};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof editor, .seq = 1u};
    (void)posting_ask_fold(posting_ask_bench_access(), &head, &editor);
    head.kind = EDITORIAL_POSTING_APPROVER_SET;
    (void)posting_ask_fold(posting_ask_bench_access(), &head, &approver);
}

static void posting_ask_audit_fuzz_setup_post(void) {
    uint8_t hash[EDITORIAL_HASH_BYTES] = {0};
    uint8_t channel = (posting_ask_audit_fuzz.flags & 0x04u) != 0u ? 7u : (uint8_t)((posting_ask_audit_fuzz_byte(2u) % 16u) + 1u);
    uint8_t start_byte = posting_ask_audit_fuzz_byte(3u);
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = channel,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + (int64_t)(int8_t)start_byte * 1000,
                                        .text = posting_ask_audit_fuzz_text()};
    posts_state *posts = posting_ask_bench_posts();
    (void)posting_ask_bench_seed_post(&spec, hash);
    posts->entries[0].state = (uint8_t)(1u + posting_ask_audit_fuzz_byte(4u) % 6u);
    posts->entries[0].revision = posting_ask_audit_fuzz_byte(5u) == 255u ? UINT32_MAX : posting_ask_audit_fuzz_byte(5u);
    posts->entries[0].image_count = posting_ask_audit_fuzz_byte(6u) == 255u ? 5u : (uint8_t)(posting_ask_audit_fuzz_byte(6u) % 5u);
    if ((posting_ask_audit_fuzz_byte(7u) & 0x40u) != 0u) posts->entries[0].channel = 0u;
    if ((posting_ask_audit_fuzz_byte(7u) & 0x80u) != 0u) {
        posts->entries[0].approver = posting_ask_audit_fuzz.person;
        posts->entries[0].hash_version = POSTS_HASH_V2;
        memcpy(posts->entries[0].approved_hash, posts->entries[0].content_hash, EDITORIAL_HASH_BYTES);
    }
    posting_ask_bench_hex(hash, EDITORIAL_HASH_BYTES, posting_ask_audit_fuzz.hash_hex);
}

static void posting_ask_audit_fuzz_setup_rules(void) {
    static const uint8_t term[] = {'f', 'u', 'z', 'z'};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    rules_cadence_set cadence = {.channel = 1u, .forbid_prices = 1u};
    if ((posting_ask_audit_fuzz.flags & 0x01u) != 0u) {
        (void)rules_apply_term_add(posting_ask_bench_rules(), term, 4u);
    }
    if ((posting_ask_audit_fuzz.flags & 0x02u) != 0u) {
        (void)rules_apply_cadence(posting_ask_bench_rules(), &cadence);
    }
    if ((posting_ask_audit_fuzz.flags & 0x04u) != 0u) {
        publications_channel channel = {.channel = 7u, .mode = EDITORIAL_MODE_DESK, .enabled = 1u};
        posting_ask_bench_pubs()->channels[6] = channel;
    }
    if ((posting_ask_audit_fuzz.flags & 0x08u) != 0u) {
        posting_ask_bench_id(event_id, 0x20u, 1u);
        (void)posting_ask_bench_seed_event_cut(event_id, 0x0002u);
        posting_ask_bench_drafting()->events[0].description_en_bytes = 14u;
    }
}

static void posting_ask_audit_fuzz_setup_blob(posting_ask_bench *bench) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const unsigned char *tail = posting_ask_audit_fuzz.data + 16u;
    uint32_t tail_bytes = posting_ask_audit_fuzz.size > 16u ? (uint32_t)(posting_ask_audit_fuzz.size - 16u) : 0u;
    posting_ask_audit_fuzz.blob_len = tail_bytes <= EDITORIAL_TEXT_MAX ? tail_bytes : EDITORIAL_TEXT_MAX;
    posting_ask_bench_put_blob(bench, posting_ask_audit_fuzz.blob_len > 0u ? tail : NULL,
                               posting_ask_audit_fuzz.blob_len, hash);
    posting_ask_bench_hex(hash, EDITORIAL_HASH_BYTES, posting_ask_audit_fuzz.blob_hex);
}

static void posting_ask_audit_fuzz_seed(posting_ask_bench *bench, const uint8_t *data, size_t size) {
    memset(&posting_ask_audit_fuzz, 0, sizeof posting_ask_audit_fuzz);
    posting_ask_audit_fuzz.bench = bench;
    posting_ask_audit_fuzz.data = data;
    posting_ask_audit_fuzz.size = size;
    posting_ask_audit_fuzz.flags = data[15] & 0x7Fu;
    posting_ask_audit_fuzz.person = data[9] == 0u ? 5u : (uint32_t)data[9];
    posting_ask_audit_fuzz.tool = POSTING_ASK_AUDIT_FUZZ_TOOLS[data[10] % 12u];
    posting_ask_audit_fuzz_set_access();
    posting_ask_audit_fuzz_setup_post();
    posting_ask_audit_fuzz_setup_rules();
    posting_ask_audit_fuzz_setup_blob(bench);
    memcpy(posting_ask_audit_fuzz.post_hex, "10000000000000000000000000000001", 33u);
}

static void posting_ask_audit_fuzz_id_hex(uint8_t tag, uint32_t num, char out[33]) {
    uint8_t item[EDITORIAL_ID_BYTES];
    posting_ask_bench_id(item, tag, num);
    posting_ask_bench_hex(item, EDITORIAL_ID_BYTES, out);
}

static void posting_ask_audit_fuzz_build_read(void) {
    uint16_t tool = posting_ask_audit_fuzz.tool;
    uint32_t offset = posting_ask_audit_fuzz_byte(18u);
    uint32_t limit = posting_ask_audit_fuzz_byte(19u);
    if (tool == POSTING_TOOL_WAITING_ALL) {
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json, "{}");
        return;
    }
    if ((posting_ask_audit_fuzz_byte(20u) & 1u) != 0u) {
        offset = offset % 7000u;
        limit = limit % 20u;
    } else {
        offset = offset % 6145u;
        limit = 1u + limit % 16u;
    }
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"offset\":%u,\"limit\":%u}", offset, limit);
}

static void posting_ask_audit_fuzz_build_show_where(void) {
    char identifier[33];
    if (posting_ask_audit_fuzz.tool == POSTING_TOOL_SHOW) {
        if ((posting_ask_audit_fuzz_byte(20u) & 1u) != 0u) posting_ask_audit_fuzz_id_hex(0x10u, 99u, identifier);
        else memcpy(identifier, posting_ask_audit_fuzz.post_hex, sizeof identifier);
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                       "{\"post_id\":\"%s\"}", identifier);
        return;
    }
    if ((posting_ask_audit_fuzz_byte(20u) & 1u) != 0u) posting_ask_audit_fuzz_id_hex(0x20u, 99u, identifier);
    else posting_ask_audit_fuzz_id_hex(0x20u, 1u, identifier);
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"event_id\":\"%s\"}", identifier);
}

static const char *posting_ask_audit_fuzz_inline_value(void) {
    static const char *const values[] = {"\"\"", "\"x\"", "\"line\\nline \xD0\xB6\"", "\"bad \xFF byte\"",
                                         "\"\\ud800\"", "7", "null", "\"price 25 EUR\""};
    return values[posting_ask_audit_fuzz_byte(34u) % 8u];
}

static void posting_ask_audit_fuzz_build_inline(uint8_t mode) {
    const char *blob = (mode & 0x02u) != 0u ? ",\"text_blob\":{}" : "";
    if ((mode & 0x04u) != 0u) {
        memset(posting_ask_audit_fuzz_inline_long, 'a', sizeof posting_ask_audit_fuzz_inline_long - 1u);
        posting_ask_audit_fuzz_inline_long[8192u + posting_ask_audit_fuzz_byte(34u) % 2u] = '\0';
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                       "{\"post_id\":\"%s\",\"text\":\"%s\"%s}", posting_ask_audit_fuzz.post_hex,
                       posting_ask_audit_fuzz_inline_long, blob);
        return;
    }
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"text\":%s%s}", posting_ask_audit_fuzz.post_hex,
                   posting_ask_audit_fuzz_inline_value(), blob);
}

static void posting_ask_audit_fuzz_build_blob_edit(void) {
    uint8_t mode = posting_ask_audit_fuzz_byte(21u);
    const char *hash = posting_ask_audit_fuzz.blob_hex;
    const char *images = "";
    uint32_t bytes = posting_ask_audit_fuzz.blob_len;
    if ((mode & 0x01u) != 0u) posting_ask_bench_corrupt_blob(posting_ask_audit_fuzz.bench, 0u, 'X');
    if ((mode & 0x02u) != 0u) posting_ask_audit_fuzz.bench->hide_blobs = true;
    if ((mode & 0x04u) != 0u) hash = POSTING_ASK_AUDIT_FUZZ_UNKNOWN_HASH;
    if ((mode & 0x10u) != 0u && bytes < EDITORIAL_TEXT_MAX) bytes += 1u;
    if ((mode & 0x20u) != 0u) bytes = EDITORIAL_TEXT_MAX + 1u;
    if ((mode & 0x40u) != 0u) images = ",\"images\":[\"a\",\"b\",\"c\",\"d\",\"e\"]";
    if ((mode & 0x80u) != 0u) images = ",\"images\":[\"A\"]";
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":%u}%s}",
                   posting_ask_audit_fuzz.post_hex, hash, bytes, images);
}

static void posting_ask_audit_fuzz_build_edit(void) {
    uint8_t mode = posting_ask_audit_fuzz_byte(33u);
    if ((mode & 0x01u) != 0u) posting_ask_audit_fuzz_build_inline(mode);
    else posting_ask_audit_fuzz_build_blob_edit();
}

static void posting_ask_audit_fuzz_build_approve(void) {
    const char *hash = (posting_ask_audit_fuzz_byte(22u) & 1u) != 0u ? POSTING_ASK_AUDIT_FUZZ_WRONG_HASH
                                                                      : posting_ask_audit_fuzz.hash_hex;
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", posting_ask_audit_fuzz.post_hex, hash);
}

static size_t posting_ask_audit_fuzz_add_pair(size_t used, uint32_t num, bool comma) {
    char identifier[33];
    posting_ask_audit_fuzz_id_hex(0x10u, num, identifier);
    return used + (size_t)snprintf(posting_ask_audit_fuzz_json + used,
                                   sizeof posting_ask_audit_fuzz_json - used,
                                   "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                   comma ? "," : "", identifier, posting_ask_audit_fuzz.hash_hex);
}

static void posting_ask_audit_fuzz_build_period(void) {
    int64_t period_from = POSTING_ASK_BENCH_START_UTC + (int64_t)(int8_t)posting_ask_audit_fuzz_byte(23u) * 100;
    int64_t period_to = period_from + (int64_t)(posting_ask_audit_fuzz_byte(24u) % 300u);
    uint32_t count = (posting_ask_audit_fuzz_byte(25u) & 0x02u) != 0u ? 65u : 1u;
    size_t used;
    if ((posting_ask_audit_fuzz_byte(25u) & 0x01u) != 0u) period_to = period_from - 1;
    if ((posting_ask_audit_fuzz_byte(25u) & 0x04u) != 0u) count = 0u;
    used = (size_t)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                            "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)period_from, (long long)period_to);
    for (uint32_t num = 1u; num <= count; num++) used = posting_ask_audit_fuzz_add_pair(used, num, num > 1u);
    (void)snprintf(posting_ask_audit_fuzz_json + used, sizeof posting_ask_audit_fuzz_json - used, "]}");
}

static void posting_ask_audit_fuzz_build_note(void) {
    uint32_t reason = posting_ask_audit_fuzz_byte(26u) % 7u;
    uint8_t mode = posting_ask_audit_fuzz_byte(27u);
    if ((mode & 0x01u) != 0u) {
        uint32_t note_bytes = (mode & 0x02u) != 0u ? 513u : 512u;
        posting_ask_audit_fuzz_note_init();
        memset(posting_ask_audit_fuzz_note, 'n', note_bytes);
        posting_ask_audit_fuzz_note[note_bytes] = '\0';
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                       "{\"post_id\":\"%s\",\"reason_code\":%u,\"note\":\"%s\"}",
                       posting_ask_audit_fuzz.post_hex, reason, posting_ask_audit_fuzz_note);
        return;
    }
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"reason_code\":%u}", posting_ask_audit_fuzz.post_hex, reason);
}

static void posting_ask_audit_fuzz_build_at(uint8_t mode) {
    if ((mode & 0x0Cu) == 0x0Cu) {
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json, "{\"post_id\":\"%s\"%s}",
                       posting_ask_audit_fuzz.post_hex, (mode & 0x10u) != 0u ? ",\"at\":\"now\"" : "");
        return;
    }
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"at\":\"2027-%02u-%02u %02u:30\"}", posting_ask_audit_fuzz.post_hex,
                   posting_ask_audit_fuzz_byte(29u) % 14u, posting_ask_audit_fuzz_byte(30u) % 33u,
                   posting_ask_audit_fuzz_byte(31u) % 25u);
}

static void posting_ask_audit_fuzz_build_schedule(void) {
    uint8_t mode = posting_ask_audit_fuzz_byte(28u);
    if ((mode & 0x01u) != 0u) {
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                       "{\"post_id\":\"%s\",\"due_utc\":-9223372036854775809}", posting_ask_audit_fuzz.post_hex);
        return;
    }
    if ((mode & 0x02u) != 0u) {
        (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                       "{\"post_id\":\"%s\",\"due_utc\":9223372036854775808}", posting_ask_audit_fuzz.post_hex);
        return;
    }
    if ((mode & 0x0Cu) != 0u) {
        posting_ask_audit_fuzz_build_at(mode);
        return;
    }
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"post_id\":\"%s\",\"due_utc\":%lld}", posting_ask_audit_fuzz.post_hex,
                   (long long)(int64_t)(int8_t)posting_ask_audit_fuzz_byte(29u) * 1000);
}

static void posting_ask_audit_fuzz_build_clear(void) {
    uint8_t mode = posting_ask_audit_fuzz_byte(30u);
    const char *site_name = (mode & 0x01u) != 0u ? "site" : "site_id";
    const char *reason_name = (mode & 0x02u) != 0u ? "stop_reason" : "reason";
    uint32_t site = (uint32_t)posting_ask_audit_fuzz_byte(31u) % 65538u;
    uint32_t reason = (uint32_t)posting_ask_audit_fuzz_byte(32u) % 13u;
    (void)snprintf(posting_ask_audit_fuzz_json, sizeof posting_ask_audit_fuzz_json,
                   "{\"%s\":%u,\"%s\":%u}", site_name, site, reason_name, reason);
}

static void posting_ask_audit_fuzz_build_low(void) {
    uint16_t tool = posting_ask_audit_fuzz.tool;
    if (tool == POSTING_TOOL_SHOW || tool == POSTING_TOOL_WHERE) posting_ask_audit_fuzz_build_show_where();
    else if (tool == POSTING_TOOL_EDIT) posting_ask_audit_fuzz_build_edit();
    else posting_ask_audit_fuzz_build_read();
}

static void posting_ask_audit_fuzz_build_high(void) {
    uint16_t tool = posting_ask_audit_fuzz.tool;
    if (tool == POSTING_TOOL_APPROVE) posting_ask_audit_fuzz_build_approve();
    else if (tool == POSTING_TOOL_APPROVE_PERIOD) posting_ask_audit_fuzz_build_period();
    else if (tool == POSTING_TOOL_REJECT || tool == POSTING_TOOL_WITHDRAW) posting_ask_audit_fuzz_build_note();
    else if (tool == POSTING_TOOL_SCHEDULE) posting_ask_audit_fuzz_build_schedule();
    else posting_ask_audit_fuzz_build_clear();
}

static void posting_ask_audit_fuzz_build(void) {
    uint16_t tool = posting_ask_audit_fuzz.tool;
    if (tool <= POSTING_TOOL_EDIT || tool == POSTING_TOOL_ALERTS || tool == POSTING_TOOL_WAITING_ALL) {
        posting_ask_audit_fuzz_build_low();
    } else {
        posting_ask_audit_fuzz_build_high();
    }
}

void posting_ask_audit_fuzz_run(posting_ask_bench *bench, const uint8_t *data, size_t size) {
    posting_ask_bench_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    posting_ask_audit_fuzz_seed(bench, data, size);
    posting_ask_audit_fuzz_build();
    call.tool = posting_ask_audit_fuzz.tool;
    call.person = posting_ask_audit_fuzz.person;
    call.args = posting_ask_audit_fuzz_json;
    if (posting_ask_bench_ask(bench, &call) == EVTEST_ARG) abort();
}

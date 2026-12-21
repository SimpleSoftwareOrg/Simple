#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

static desk_sys_kit ctest_kit;
static _Alignas(8) unsigned char ctest_pack[8192];
static work_step dcnt_steps[4];
static char dcnt_inner[1024];
static char dcnt_claim_buf[2048];
static char dcnt_long_buf[320];
static char dcnt_wrap_buf[16384];
static const char dcnt_not_found_json[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"not_found\"}],\"isError\":true}}";

static void dcnt_hex(const uint8_t src[32], char dst[65]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        dst[idx * 2u] = digits[(src[idx] >> 4u) & 0x0Fu];
        dst[idx * 2u + 1u] = digits[src[idx] & 0x0Fu];
    }
    dst[64] = '\0';
}

static void dcnt_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 30u;
    step->pos_x = 920u;
    step->pos_y = 660u;
    if (text_ref != NULL) memcpy(step->text_ref, text_ref, strlen(text_ref));
}

static bool dcnt_load_playbook(void) {
    work_playbook_loaded hdr = {0};
    uint32_t bytes;
    dcnt_step(&dcnt_steps[0], WORK_STEP_TYPE, "title", 0u);
    dcnt_step(&dcnt_steps[1], WORK_STEP_TYPE, "body_text", 0u);
    dcnt_step(&dcnt_steps[2], WORK_STEP_UPLOAD, "image_1", 0u);
    dcnt_step(&dcnt_steps[3], WORK_STEP_CLICK, NULL, WORK_STEP_FLAG_SUBMIT);
    desk_sys_kit_fill(hdr.playbook_hash, WORK_HASH_BYTES, 17u);
    hdr.wait_budget_ticks = 300u;
    hdr.step_cap = 16u;
    hdr.step_count = 4u;
    hdr.gate_step = 3u;
    bytes = run_pack_playbook(&hdr, dcnt_steps, ctest_pack, sizeof ctest_pack);
    return bytes != 0u && desk_sys_kit_step(&ctest_kit, WORK_PLAYBOOK_LOADED, ctest_pack, bytes);
}

static bool dcnt_drive_req(void) {
    for (uint32_t step = 0u; step < 3u; step++) {
        if (!desk_sys_kit_clock_tick(&ctest_kit, 0u)) return false;
        if (ctest_kit.has_pending_req != 0u) return true;
    }
    return false;
}

static bool dcnt_setup(uint32_t action_cap) {
    if (!desk_sys_kit_open(&ctest_kit)) return false;
    if (!desk_sys_kit_monitor_up(&ctest_kit, 1u)) return false;
    if (!desk_sys_kit_unlock_site(&ctest_kit, 1u, 17u)) return false;
    if (!desk_sys_kit_configure_guest(&ctest_kit, action_cap, 5u, 2u)) return false;
    if (!desk_sys_kit_config_club(&ctest_kit, 0u, 5u, 60u)) return false;
    return dcnt_load_playbook();
}

typedef struct dcnt_claim_spec {
    const uint8_t *text_hash;
    uint32_t text_len;
    const uint8_t *img_hash;
    uint32_t img_len;
} dcnt_claim_spec;

static void dcnt_make_claim(char out_buf[2048], const dcnt_claim_spec *spec) {
    char pb_hex[65], ct_hex[65], th_hex[65], ih_hex[65];
    uint8_t pb_raw[32], ct_raw[32];
    int32_t ilen;
    desk_sys_kit_fill(pb_raw, 32u, 17u); desk_sys_kit_fill(ct_raw, 32u, 41u);
    dcnt_hex(pb_raw, pb_hex); dcnt_hex(ct_raw, ct_hex);
    dcnt_hex(spec->text_hash, th_hex); dcnt_hex(spec->img_hash, ih_hex);
    if (spec->img_len > 0u) {
        ilen = snprintf(dcnt_inner, sizeof dcnt_inner,
            "{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
            "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
            "\\\"playbook_hash\\\":\\\"%s\\\",\\\"content_hash\\\":\\\"%s\\\","
            "\\\"lease_seq\\\":7,\\\"lease_end_utc\\\":1800000000,\\\"site_id\\\":1,\\\"flags\\\":0,"
            "\\\"text_hash\\\":\\\"%s\\\",\\\"text_bytes\\\":%u,"
            "\\\"images\\\":[{\\\"hash\\\":\\\"%s\\\",\\\"bytes\\\":%u}]}",
            pb_hex, ct_hex, th_hex, spec->text_len, ih_hex, spec->img_len);
    } else {
        ilen = snprintf(dcnt_inner, sizeof dcnt_inner,
            "{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
            "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
            "\\\"playbook_hash\\\":\\\"%s\\\",\\\"content_hash\\\":\\\"%s\\\","
            "\\\"lease_seq\\\":7,\\\"lease_end_utc\\\":1800000000,\\\"site_id\\\":1,\\\"flags\\\":0,"
            "\\\"text_hash\\\":\\\"%s\\\",\\\"text_bytes\\\":%u,\\\"images\\\":[]}",
            pb_hex, ct_hex, th_hex, spec->text_len);
    }
    (void)ilen;
    (void)snprintf(out_buf, 2048u,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}]}}", dcnt_inner);
}

static bool dcnt_headers_ok(void) {
    return desk_sys_kit_req_header_is(&ctest_kit, 0u, "MCP-Protocol-Version", "2026-07-28") &&
           desk_sys_kit_req_header_is(&ctest_kit, 1u, "Mcp-Method", "tools/call") &&
           desk_sys_kit_req_header_is(&ctest_kit, 2u, "Mcp-Name", "posting");
}

static bool dcnt_body_has(const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || ctest_kit.pending_req_body_len < nlen) return false;
    for (uint32_t pos = 0u; pos + nlen <= ctest_kit.pending_req_body_len; pos++) {
        if (memcmp(ctest_kit.pending_req_body + pos, needle, nlen) == 0) return true;
    }
    return false;
}

static void dcnt_assert_headers(ctest_t *test, const char *action) {
    CHECK(test, dcnt_headers_ok() && dcnt_body_has(action));
}

static void dcnt_step_verify(ctest_t *test, uint8_t seed) {
    CHECK(test, desk_sys_kit_drain_input(&ctest_kit));
    CHECK(test, desk_sys_kit_answer_screen(&ctest_kit, seed));
    CHECK(test, desk_sys_kit_answer_verify(&ctest_kit, WORK_VERIFY_YES));
}

static uint32_t dcnt_wrap_reply(const char *text, uint32_t text_len) {
    static const char prefix[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    static const char suffix[] = "\"}],\"isError\":false}}";
    static const char digits[] = "0123456789abcdef";
    uint32_t pos = (uint32_t)(sizeof prefix - 1u);
    if (text_len > sizeof dcnt_wrap_buf - pos - (sizeof suffix - 1u)) return 0u;
    memcpy(dcnt_wrap_buf, prefix, pos);
    for (uint32_t index = 0u; index < text_len; index++) {
        unsigned char value = (unsigned char)text[index];
        if (value == '"' || value == '\\') {
            dcnt_wrap_buf[pos] = '\\'; dcnt_wrap_buf[pos + 1u] = (char)value; pos += 2u;
        } else if (value < 0x20u) {
            dcnt_wrap_buf[pos] = '\\'; dcnt_wrap_buf[pos + 1u] = 'u'; dcnt_wrap_buf[pos + 2u] = '0';
            dcnt_wrap_buf[pos + 3u] = '0'; dcnt_wrap_buf[pos + 4u] = digits[(value >> 4u) & 0x0Fu];
            dcnt_wrap_buf[pos + 5u] = digits[value & 0x0Fu]; pos += 6u;
        } else { dcnt_wrap_buf[pos] = (char)value; pos += 1u; }
    }
    memcpy(dcnt_wrap_buf + pos, suffix, sizeof suffix - 1u);
    return pos + (uint32_t)(sizeof suffix - 1u);
}

static bool dcnt_answer_blob(const void *body, uint32_t len) {
    uint32_t wrapped = dcnt_wrap_reply(body, len);
    return wrapped > 0u && desk_sys_kit_answer_blob_bytes(&ctest_kit, 200u, dcnt_wrap_buf, wrapped);
}

static void dcnt_claim_and_answer_text(ctest_t *test, uint32_t cap, const void *body, uint32_t len) {
    CHECK(test, dcnt_setup(cap));
    CHECK(test, dcnt_drive_req());
    dcnt_assert_headers(test, "\"action\":\"desk_claim\"");
    CHECK(test, desk_sys_kit_answer_club(&ctest_kit, 200u, dcnt_claim_buf, true));
    CHECK(test, dcnt_drive_req());
    dcnt_assert_headers(test, "\"action\":\"desk_blob\"");
    CHECK(test, dcnt_answer_blob(body, len));
}

static void dcnt_check_two_fields_journal(ctest_t *test) {
    uint16_t key_seq[2] = {GUEST_KEY_J, GUEST_KEY_A};
    CHECK(test, desk_sys_kit_drain_input(&ctest_kit));
    CHECK(test, !desk_sys_kit_journal_has(&ctest_kit, "Jazz Night!"));
    CHECK(test, !desk_sys_kit_journal_has(&ctest_kit, "Doors at 8"));
    CHECK(test, !desk_sys_kit_journal_has_bytes(&ctest_kit, key_seq, sizeof key_seq));
    CHECK(test, desk_sys_kit_journal_has(&ctest_kit, "/media/image_1"));
    CHECK(test, ctest_kit.counts.driver_keys > 20u);
}

static void t_desk_content_two_fields_no_text_or_keys_in_journal(ctest_t *test) {
    static const char text_json[] = "{\"title\":\"Jazz Night!\",\"body_text\":\"Doors at 8\\tSharp\"}";
    static const char img_bytes[] = "FAKEPNG1234";
    uint8_t text_hash[32], img_hash[32];
    dcnt_claim_spec spec;
    CHECK(test, sha256_of(text_json, sizeof text_json - 1u, text_hash));
    CHECK(test, sha256_of(img_bytes, sizeof img_bytes - 1u, img_hash));
    spec = (dcnt_claim_spec){text_hash, sizeof text_json - 1u, img_hash, sizeof img_bytes - 1u};
    dcnt_make_claim(dcnt_claim_buf, &spec);
    dcnt_claim_and_answer_text(test, 32u, text_json, sizeof text_json - 1u);
    CHECK(test, dcnt_drive_req());
    CHECK(test, dcnt_answer_blob(img_bytes, sizeof img_bytes - 1u));
    CHECK_EQ_U64(test, ctest_kit.has_pending_stage, 1u);
    CHECK(test, desk_sys_kit_answer_stage(&ctest_kit, 1u, 1u, 0u));
    CHECK(test, run_is_active(desk_sys_kit_run(&ctest_kit)));
    dcnt_step_verify(test, 10u);
    dcnt_step_verify(test, 20u);
    dcnt_check_two_fields_journal(test);
}

static void t_desk_content_hash_mismatch_fails_before_step(ctest_t *test) {
    static const char good_json[] = "{\"title\":\"Approved\"}";
    static const char bad_json[] = "{\"title\":\"Tampered\"}";
    uint8_t good_hash[32], img_hash[32] = {0};
    dcnt_claim_spec spec;
    CHECK(test, sha256_of(good_json, sizeof good_json - 1u, good_hash));
    spec = (dcnt_claim_spec){good_hash, sizeof good_json - 1u, img_hash, 0u};
    dcnt_make_claim(dcnt_claim_buf, &spec);
    dcnt_claim_and_answer_text(test, 32u, bad_json, sizeof bad_json - 1u);
    CHECK_EQ_U64(test, ctest_kit.counts.steps_started, 0u);
    CHECK_EQ_U64(test, ctest_kit.counts.driver_keys, 0u);
    CHECK_EQ_U64(test, ctest_kit.has_fail_detail, 1u);
    CHECK_EQ_U64(test, ctest_kit.last_fail_detail.fail_code, 2u);
    CHECK_EQ_U64(test, ctest_kit.counts.club_report_queued_count, 1u);
    CHECK_EQ_U64(test, ctest_kit.reports[0].result, 2u);
}

static void t_desk_content_untypeable_fails_before_first_key(ctest_t *test) {
    static const unsigned char bad_json[] = {
        '{', '"', 't', 'i', 't', 'l', 'e', '"', ':', '"', 'H', 'i', 0xC3u, 0xA9u, 0xD0u, 0x90u, '"', '}'
    };
    uint8_t bad_hash[32], img_hash[32] = {0};
    dcnt_claim_spec spec;
    CHECK(test, sha256_of(bad_json, sizeof bad_json, bad_hash));
    spec = (dcnt_claim_spec){bad_hash, sizeof bad_json, img_hash, 0u};
    dcnt_make_claim(dcnt_claim_buf, &spec);
    dcnt_claim_and_answer_text(test, 32u, bad_json, sizeof bad_json);
    CHECK_EQ_U64(test, ctest_kit.counts.steps_started, 0u);
    CHECK_EQ_U64(test, ctest_kit.counts.driver_keys, 0u);
    CHECK_EQ_U64(test, ctest_kit.last_fail_detail.fail_code, 6u);
    CHECK_EQ_U64(test, ctest_kit.last_fail_detail.untypeable_count, 2u);
    CHECK_EQ_U64(test, ctest_kit.counts.club_report_queued_count, 1u);
    CHECK(test, dcnt_drive_req());
    CHECK(test, dcnt_body_has("text not typeable"));
    CHECK(test, dcnt_body_has("\"untypeable_count\":2"));
}

static void t_desk_content_missing_and_oversize_blob_fail(ctest_t *test) {
    static const char text_json[] = "{\"title\":\"Ok\"}";
    uint8_t text_hash[32], img_hash[32];
    dcnt_claim_spec spec;
    CHECK(test, sha256_of(text_json, sizeof text_json - 1u, text_hash));
    desk_sys_kit_fill(img_hash, 32u, 77u);
    spec = (dcnt_claim_spec){text_hash, sizeof text_json - 1u, img_hash, 1048577u};
    dcnt_make_claim(dcnt_claim_buf, &spec);
    CHECK(test, dcnt_setup(32u));
    CHECK(test, dcnt_drive_req());
    CHECK(test, desk_sys_kit_answer_club(&ctest_kit, 200u, dcnt_claim_buf, true));
    CHECK_EQ_U64(test, ctest_kit.counts.steps_started, 0u);
    CHECK_EQ_U64(test, ctest_kit.last_fail_detail.fail_code, 4u);
    CHECK_EQ_U64(test, ctest_kit.counts.club_report_queued_count, 1u);
    spec.img_len = 0u;
    dcnt_make_claim(dcnt_claim_buf, &spec);
    CHECK(test, dcnt_setup(32u));
    CHECK(test, dcnt_drive_req());
    CHECK(test, desk_sys_kit_answer_club(&ctest_kit, 200u, dcnt_claim_buf, true));
    CHECK(test, dcnt_drive_req());
    CHECK(test, desk_sys_kit_answer_blob_bytes(&ctest_kit, 200u, dcnt_not_found_json, sizeof dcnt_not_found_json - 1u));
    CHECK_EQ_U64(test, ctest_kit.last_fail_detail.fail_code, 1u);
    CHECK_EQ_U64(test, ctest_kit.counts.steps_started, 0u);
}

static void dcnt_check_delays(ctest_t *test, uint32_t count) {
    CHECK_EQ_U64(test, ctest_kit.counts.driver_keys, count);
    for (uint32_t idx = 0u; idx < count; idx++) {
        CHECK(test, ctest_kit.drv_trace[idx].delay_us >= 20000u);
        CHECK(test, ctest_kit.drv_trace[idx].delay_us <= 85000u);
    }
}

static void t_desk_content_long_field_caps_and_pacing_hold(ctest_t *test) {
    uint8_t text_hash[32], img_hash[32] = {0};
    uint32_t pos = 10u;
    dcnt_claim_spec spec;
    memcpy(dcnt_long_buf, "{\"title\":\"", 10u);
    for (uint32_t idx = 0u; idx < 120u; idx++) dcnt_long_buf[pos++] = 'a';
    memcpy(dcnt_long_buf + pos, "\",\"body_text\":\"Second\"}", 23u);
    pos += 23u;
    CHECK(test, sha256_of(dcnt_long_buf, pos, text_hash));
    spec = (dcnt_claim_spec){text_hash, pos, img_hash, 0u};
    dcnt_make_claim(dcnt_claim_buf, &spec);
    dcnt_claim_and_answer_text(test, 1u, dcnt_long_buf, pos);
    CHECK(test, desk_sys_kit_drain_input(&ctest_kit));
    dcnt_check_delays(test, 240u);
    CHECK(test, desk_sys_kit_answer_screen(&ctest_kit, 10u));
    CHECK(test, desk_sys_kit_answer_verify(&ctest_kit, WORK_VERIFY_YES));
    CHECK_EQ_U64(test, ctest_kit.last_step_rc, EVSTEP_DONE);
    CHECK_EQ_U64(test, ctest_kit.counts.run_ended_count, 1u);
    CHECK_EQ_U64(test, ctest_kit.run_ends[0].stop_reason, 4u);
}

CTEST_SUITE("desk_content",
            {"desk_content_two_fields_no_text_or_keys_in_journal",
             t_desk_content_two_fields_no_text_or_keys_in_journal},
            {"desk_content_hash_mismatch_fails_before_step", t_desk_content_hash_mismatch_fails_before_step},
            {"desk_content_untypeable_fails_before_first_key", t_desk_content_untypeable_fails_before_first_key},
            {"desk_content_missing_and_oversize_blob_fail", t_desk_content_missing_and_oversize_blob_fail},
            {"desk_content_long_field_caps_and_pacing_hold", t_desk_content_long_field_caps_and_pacing_hold})

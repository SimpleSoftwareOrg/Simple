#include <stdio.h>
#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static desk_root_kit rcnt_kit;
static char rcnt_inner[1024];
static char rcnt_claim_buf[2048];
static work_step rcnt_steps[4];

static void rcnt_hex(const uint8_t src[32], char dst[65]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        dst[idx * 2u] = digits[(src[idx] >> 4u) & 0x0Fu];
        dst[idx * 2u + 1u] = digits[src[idx] & 0x0Fu];
    }
    dst[64] = '\0';
}

typedef struct rcnt_claim_spec {
    const uint8_t *text_hash;
    uint32_t text_len;
    const uint8_t *img_hash;
    uint32_t img_len;
} rcnt_claim_spec;

static void rcnt_build_claim(char out_buf[2048], const rcnt_claim_spec *spec) {
    char pb_hex[65], ct_hex[65], th_hex[65], ih_hex[65];
    uint8_t pb_raw[32], ct_raw[32];
    desk_kit_fill_bytes(pb_raw, 32u, DESK_KIT_HASH_SEED);
    desk_kit_fill_bytes(ct_raw, 32u, 41u);
    rcnt_hex(pb_raw, pb_hex); rcnt_hex(ct_raw, ct_hex);
    rcnt_hex(spec->text_hash, th_hex); rcnt_hex(spec->img_hash, ih_hex);
    if (spec->img_len > 0u) {
        (void)snprintf(rcnt_inner, sizeof rcnt_inner,
            "{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"a1a2a3a4a5a6a7a8a9aaabacadaeafb0\\\","
            "\\\"pub_id\\\":\\\"b1b2b3b4b5b6b7b8b9babbbcbdbebfc0\\\","
            "\\\"playbook_hash\\\":\\\"%s\\\",\\\"content_hash\\\":\\\"%s\\\","
            "\\\"lease_seq\\\":11,\\\"lease_end_utc\\\":1800000000,\\\"site_id\\\":1,\\\"flags\\\":0,"
            "\\\"text_hash\\\":\\\"%s\\\",\\\"text_bytes\\\":%u,"
            "\\\"images\\\":[{\\\"hash\\\":\\\"%s\\\",\\\"bytes\\\":%u}]}",
            pb_hex, ct_hex, th_hex, spec->text_len, ih_hex, spec->img_len);
    } else {
        (void)snprintf(rcnt_inner, sizeof rcnt_inner,
            "{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"a1a2a3a4a5a6a7a8a9aaabacadaeafb0\\\","
            "\\\"pub_id\\\":\\\"b1b2b3b4b5b6b7b8b9babbbcbdbebfc0\\\","
            "\\\"playbook_hash\\\":\\\"%s\\\",\\\"content_hash\\\":\\\"%s\\\","
            "\\\"lease_seq\\\":11,\\\"lease_end_utc\\\":1800000000,\\\"site_id\\\":1,\\\"flags\\\":0,"
            "\\\"text_hash\\\":\\\"%s\\\",\\\"text_bytes\\\":%u,\\\"images\\\":[]}",
            pb_hex, ct_hex, th_hex, spec->text_len);
    }
    (void)snprintf(out_buf, 2048u,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}]}}", rcnt_inner);
}

static bool rcnt_setup_live(void) {
    desk_kit_reset(&rcnt_kit, 1700000000);
    rcnt_kit.auto_answer_landmark = 1u;
    rcnt_kit.auto_answer_verifier = 1u;
    rcnt_kit.auto_answer_preview = 1u;
    rcnt_kit.auto_answer_readback = 1u;
    rcnt_kit.auto_rb_live = 1u;
    if (!desk_kit_start(&rcnt_kit)) return false;
    if (!desk_kit_configure_desk(&rcnt_kit)) return false;
    desk_kit_bring_qmp_up(&rcnt_kit);
    return desk_kit_run_turns(&rcnt_kit, 4u, 200u);
}

static bool rcnt_load_two_field_book(void) {
    memset(rcnt_steps, 0, sizeof rcnt_steps);
    rcnt_steps[0].kind = WORK_STEP_TYPE; memcpy(rcnt_steps[0].text_ref, "title", 5u); rcnt_steps[0].cap_ticks = 30u;
    rcnt_steps[1].kind = WORK_STEP_TYPE; memcpy(rcnt_steps[1].text_ref, "body_text", 9u); rcnt_steps[1].cap_ticks = 30u;
    rcnt_steps[2].kind = WORK_STEP_UPLOAD; memcpy(rcnt_steps[2].text_ref, "image_1", 7u); rcnt_steps[2].cap_ticks = 30u;
    rcnt_steps[3].kind = WORK_STEP_CLICK; rcnt_steps[3].flags = WORK_STEP_FLAG_SUBMIT; rcnt_steps[3].cap_ticks = 30u;
    rcnt_steps[3].pos_x = 920u; rcnt_steps[3].pos_y = 660u;
    return desk_kit_load_custom_playbook(&rcnt_kit, rcnt_steps, 4u, 3u);
}

static bool rcnt_qcodes_in_order(const char *const *qcodes, uint32_t count) {
    const char *cursor = qmpsim_recorded(&rcnt_kit.qmp).ptr;
    char needle[64];
    for (uint32_t idx = 0u; idx < count; idx++) {
        int32_t nlen = snprintf(needle, sizeof needle, "\"type\":\"qcode\",\"data\":\"%s\"", qcodes[idx]);
        const char *hit;
        if (nlen <= 0 || cursor == NULL) return false;
        hit = strstr(cursor, needle);
        if (hit == NULL) return false;
        cursor = hit + (size_t)nlen;
    }
    return true;
}

static void rcnt_check_no_leaked_content(ctest_t *test) {
    static const uint16_t raw_band_seq[4] = {GUEST_KEY_B, GUEST_KEY_A, GUEST_KEY_N, GUEST_KEY_D};
    static const uint16_t raw_band_ev[4] = {GUEST_KEY_SHIFT, GUEST_KEY_B, GUEST_KEY_B, GUEST_KEY_SHIFT};
    static const uint16_t raw_body_seq[4] = {GUEST_KEY_H, GUEST_KEY_I, GUEST_KEY_SPACE, GUEST_KEY_G};
    CHECK(test, !desk_kit_scan_events_for(&rcnt_kit, "Band!"));
    CHECK(test, !desk_kit_scan_events_for(&rcnt_kit, "Hi "));
    CHECK(test, !desk_kit_scan_events_raw(&rcnt_kit, raw_band_seq, sizeof raw_band_seq));
    CHECK(test, !desk_kit_scan_events_raw(&rcnt_kit, raw_band_ev, sizeof raw_band_ev));
    CHECK(test, !desk_kit_scan_events_raw(&rcnt_kit, raw_body_seq, sizeof raw_body_seq));
    CHECK(test, desk_kit_scan_events_for(&rcnt_kit, "/media/image_1"));
}

static const char rcnt_ack_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static bool rcnt_escape(unsigned char value) {
    return value == '"' || value == '\\';
}

static uint32_t rcnt_escape_len(unsigned char value) {
    if (rcnt_escape(value)) return 2u;
    return value < 0x20u ? 6u : 1u;
}

static uint32_t rcnt_put_escaped(char *out, uint32_t pos, unsigned char value) {
    static const char digits[] = "0123456789abcdef";
    if (rcnt_escape(value)) {
        out[pos] = '\\'; out[pos + 1u] = (char)value; return pos + 2u;
    }
    if (value < 0x20u) {
        out[pos] = '\\'; out[pos + 1u] = 'u'; out[pos + 2u] = '0'; out[pos + 3u] = '0';
        out[pos + 4u] = digits[(value >> 4u) & 0x0Fu]; out[pos + 5u] = digits[value & 0x0Fu]; return pos + 6u;
    }
    out[pos] = (char)value;
    return pos + 1u;
}

static uint32_t rcnt_wrap_reply(const char *text, uint32_t text_len, char *out, uint32_t cap) {
    static const char prefix[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    static const char suffix[] = "\"}],\"isError\":false}}";
    uint32_t pos = (uint32_t)(sizeof prefix - 1u);
    if (cap <= pos || text_len > cap || pos + text_len >= cap) return 0u;
    memcpy(out, prefix, pos);
    for (uint32_t index = 0u; index < text_len; index++) {
        unsigned char value = (unsigned char)text[index];
        uint32_t need = rcnt_escape_len(value);
        if (pos + need + (uint32_t)(sizeof suffix - 1u) >= cap) return 0u;
        pos = rcnt_put_escaped(out, pos, value);
    }
    memcpy(out + pos, suffix, sizeof suffix - 1u);
    return pos + (uint32_t)(sizeof suffix - 1u);
}

static void rcnt_queue_live_job(const char *text_json, uint32_t text_len,
                                const char *img_bytes, uint32_t img_len) {
    static char text_wrap[16384], img_wrap[2048];
    uint32_t text_wrapped = rcnt_wrap_reply(text_json, text_len, text_wrap, sizeof text_wrap);
    uint32_t img_wrapped = rcnt_wrap_reply(img_bytes, img_len, img_wrap, sizeof img_wrap);
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_claim_buf});
    desk_kit_queue_club_bytes(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, text_wrap}, text_wrapped);
    desk_kit_queue_club_bytes(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, img_wrap}, img_wrapped);
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_ack_body});
}

static void rcnt_check_all_requests_have_headers(ctest_t *test) {
    CHECK(test, rcnt_kit.club_req_count >= 4u);
    for (uint32_t idx = 0u; idx < rcnt_kit.club_req_count; idx++) {
        CHECK(test, desk_kit_req_has_mcp_headers(&rcnt_kit, idx));
    }
}

static void t_desk_root_content_types_bytes_and_clears_media(ctest_t *test) {
    static const char text_json[] = "{\"title\":\"Band!\",\"body_text\":\"Hi Go\"}";
    static const char img_bytes[] = "PNGTESTDATA99";
    static const char *const want_qcodes[] = {
        "shift", "b", "b", "shift", "a", "a", "n", "n", "d", "d", "shift", "1", "1", "shift",
        "shift", "h", "h", "shift", "i", "i", "spc", "spc", "shift", "g", "g", "shift", "o", "o"
    };
    uint8_t text_hash[32], img_hash[32];
    rcnt_claim_spec spec;
    CHECK(test, sha256_of(text_json, sizeof text_json - 1u, text_hash));
    CHECK(test, sha256_of(img_bytes, sizeof img_bytes - 1u, img_hash));
    spec = (rcnt_claim_spec){text_hash, sizeof text_json - 1u, img_hash, sizeof img_bytes - 1u};
    rcnt_build_claim(rcnt_claim_buf, &spec);
    CHECK(test, rcnt_setup_live());
    CHECK(test, rcnt_load_two_field_book());
    rcnt_queue_live_job(text_json, sizeof text_json - 1u, img_bytes, sizeof img_bytes - 1u);
    CHECK(test, desk_kit_run_turns(&rcnt_kit, 16u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 1u);
    CHECK(test, desk_kit_has_media_file(&rcnt_kit, "image_1", img_bytes, sizeof img_bytes - 1u));
    CHECK(test, desk_kit_run_turns(&rcnt_kit, 180u, 500u));
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 0u);
    CHECK(test, rcnt_qcodes_in_order(want_qcodes, 28u));
    rcnt_check_all_requests_have_headers(test);
    rcnt_check_no_leaked_content(test);
    CHECK(test, desk_kit_replay_matches_live(&rcnt_kit));
}

static void rcnt_run_bad_claim(ctest_t *test, const uint8_t claim_hash[32], uint32_t claim_len,
                               const char *reply_bytes) {
    static char wrapped[8192];
    uint8_t zero_hash[32] = {0};
    rcnt_claim_spec spec = {claim_hash, claim_len, zero_hash, 0u};
    uint32_t wrapped_len = rcnt_wrap_reply(reply_bytes, claim_len, wrapped, sizeof wrapped);
    rcnt_build_claim(rcnt_claim_buf, &spec);
    CHECK(test, wrapped_len > 0u);
    CHECK(test, rcnt_setup_live());
    CHECK(test, rcnt_load_two_field_book());
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_claim_buf});
    desk_kit_queue_club_bytes(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, wrapped}, wrapped_len);
    CHECK(test, desk_kit_run_turns(&rcnt_kit, 24u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&rcnt_kit, "input-send-event"), 0u);
}

static void t_desk_root_content_hash_mismatch_and_untypeable(ctest_t *test) {
    static const char good_json[] = "{\"title\":\"Good\"}";
    static const char bad_json[] = "{\"title\":\"Bad!\"}";
    static const unsigned char utf8_bad[] = {
        '{', '"', 't', 'i', 't', 'l', 'e', '"', ':', '"', 'X', 0xE2u, 0x80u, 0xAEu, '"', '}'
    };
    uint8_t good_hash[32], utf8_hash[32];
    CHECK(test, sha256_of(good_json, sizeof good_json - 1u, good_hash));
    rcnt_run_bad_claim(test, good_hash, sizeof good_json - 1u, bad_json);
    CHECK(test, desk_kit_req_has(&rcnt_kit, 2u, "blob hash mismatch"));
    CHECK(test, sha256_of(utf8_bad, sizeof utf8_bad, utf8_hash));
    rcnt_run_bad_claim(test, utf8_hash, sizeof utf8_bad, (const char *)utf8_bad);
    CHECK(test, desk_kit_req_has(&rcnt_kit, 2u, "text not typeable"));
    CHECK(test, desk_kit_req_has(&rcnt_kit, 2u, "\"untypeable_count\":1"));
}

static const char rcnt_club_manual_answer[] =
    "{\"jsonrpc\":\"2.0\",\"id\":9,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"Manual and desk concert\"}],\"isError\":false}}";

static void t_desk_root_content_club_manual_desk_blob_answer(ctest_t *test) {
    uint8_t text_hash[32], zero_hash[32] = {0};
    rcnt_claim_spec spec;
    CHECK(test, sha256_of("Manual and desk concert", 23u, text_hash));
    spec = (rcnt_claim_spec){text_hash, 23u, zero_hash, 0u};
    rcnt_build_claim(rcnt_claim_buf, &spec);
    CHECK(test, rcnt_setup_live());
    CHECK(test, rcnt_load_two_field_book());
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_claim_buf});
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_club_manual_answer});
    desk_kit_queue_club(&rcnt_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, rcnt_ack_body});
    CHECK(test, desk_kit_run_turns(&rcnt_kit, 24u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&rcnt_kit, "input-send-event"), 0u);
    CHECK(test, desk_kit_req_has(&rcnt_kit, 1u, "\"action\":\"desk_blob\""));
    CHECK(test, desk_kit_req_has(&rcnt_kit, 2u, "\"action\":\"desk_report\""));
    CHECK(test, desk_kit_req_has(&rcnt_kit, 2u, "bad content"));
    CHECK(test, !desk_kit_scan_events_for(&rcnt_kit, "Manual and desk concert"));
}

static void t_desk_root_media_cleared_on_restart_and_before_claim(ctest_t *test) {
    ports_kfs_t media;
    CHECK(test, rcnt_setup_live());
    media = simfs_port(&rcnt_kit.media_fs);
    CHECK_EQ_I64(test, media.ops->replace(media.ctx, core_str_from_cstr("image_1"), (ports_bytes_t){"stale", 5u}, 0640u),
                 PORTS_KFS_OK);
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 1u);
    memset(&rcnt_kit.app, 0, sizeof rcnt_kit.app);
    rcnt_kit.host_lock_held = 0u;
    rcnt_kit.qmp_send_seen = 0u;
    rcnt_kit.qmp_recv_seen = 0u;
    CHECK(test, desk_kit_start(&rcnt_kit));
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 0u);
    CHECK_EQ_I64(test, media.ops->replace(media.ctx, core_str_from_cstr("image_2"), (ports_bytes_t){"left", 4u}, 0640u),
                 PORTS_KFS_OK);
    desk_kit_stop(&rcnt_kit);
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 0u);
    CHECK(test, desk_kit_start(&rcnt_kit));
    CHECK_EQ_I64(test, media.ops->replace(media.ctx, core_str_from_cstr("image_3"), (ports_bytes_t){"next", 4u}, 0640u),
                 PORTS_KFS_OK);
    desk_kit_bring_qmp_up(&rcnt_kit);
    CHECK(test, desk_kit_run_turns(&rcnt_kit, 8u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_media(&rcnt_kit), 0u);
}

CTEST_SUITE("desk_root_content",
            {"desk_root_content_types_bytes_and_clears_media",
             t_desk_root_content_types_bytes_and_clears_media},
            {"desk_root_content_hash_mismatch_and_untypeable",
             t_desk_root_content_hash_mismatch_and_untypeable},
            {"desk_root_content_club_manual_desk_blob_answer",
             t_desk_root_content_club_manual_desk_blob_answer},
            {"desk_root_media_cleared_on_restart_and_before_claim",
             t_desk_root_media_cleared_on_restart_and_before_claim})

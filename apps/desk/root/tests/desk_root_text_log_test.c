#include <stdio.h>
#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/desk/work/content_bind/content_bind.h"

enum {
    TXTLOG_KIND_MAX = 8300,
    TXTLOG_KEY_MAX = 128,
    TXTLOG_COLLECT_MAX = 4096
};

static const char txtlog_text_value[] = "Spring showcase in the east hall at eight";
static const char txtlog_text_json[] = "{\"title\":\"Spring showcase in the east hall at eight\"}";
static const char txtlog_ack_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";
static desk_root_kit txtlog_kit;
static char txtlog_inner[1024];
static char txtlog_claim_buf[2048];
static work_step txtlog_steps[4];
static uint16_t txtlog_want_all[TXTLOG_KEY_MAX];
static uint16_t txtlog_want_press[TXTLOG_KEY_MAX];
static uint32_t txtlog_want_all_count;
static uint32_t txtlog_want_press_count;
static unsigned char txtlog_want_all_bytes[TXTLOG_KEY_MAX * 2u];
static unsigned char txtlog_want_press_bytes[TXTLOG_KEY_MAX * 2u];
static uint32_t txtlog_want_all_byte_count;
static uint32_t txtlog_want_press_byte_count;
static uint16_t txtlog_seen_all[TXTLOG_COLLECT_MAX];
static uint16_t txtlog_seen_press[TXTLOG_COLLECT_MAX];
static uint32_t txtlog_seen_all_count;
static uint32_t txtlog_seen_press_count;
static uint32_t txtlog_step_counts[TXTLOG_KIND_MAX];
static uint32_t txtlog_guestmon_key_count;
static uint32_t txtlog_log_bytes;
static bool txtlog_payload_leak;
static bool txtlog_step_started;
static bool txtlog_step_open;
static bool txtlog_step_ended;

typedef struct txtlog_claim_spec {
    const uint8_t *text_hash;
    uint32_t text_len;
} txtlog_claim_spec;

typedef struct txtlog_key_value {
    uint16_t key_code;
    uint8_t pressed;
    uint8_t reserved;
} txtlog_key_value;

static void txtlog_hex(const uint8_t src[32], char dst[65]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0u; index < 32u; index++) {
        dst[index * 2u] = digits[(src[index] >> 4u) & 0x0Fu];
        dst[index * 2u + 1u] = digits[src[index] & 0x0Fu];
    }
    dst[64] = '\0';
}

static void txtlog_build_claim(const txtlog_claim_spec *spec) {
    char pb_hex[65];
    char ct_hex[65];
    char th_hex[65];
    uint8_t pb_raw[32];
    uint8_t ct_raw[32];
    desk_kit_fill_bytes(pb_raw, 32u, DESK_KIT_HASH_SEED);
    desk_kit_fill_bytes(ct_raw, 32u, 41u);
    txtlog_hex(pb_raw, pb_hex);
    txtlog_hex(ct_raw, ct_hex);
    txtlog_hex(spec->text_hash, th_hex);
    (void)snprintf(txtlog_inner, sizeof txtlog_inner,
        "{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"a1a2a3a4a5a6a7a8a9aaabacadaeafb0\\\","
        "\\\"pub_id\\\":\\\"b1b2b3b4b5b6b7b8b9babbbcbdbebfc0\\\","
        "\\\"playbook_hash\\\":\\\"%s\\\",\\\"content_hash\\\":\\\"%s\\\","
        "\\\"lease_seq\\\":11,\\\"lease_end_utc\\\":1800000000,\\\"site_id\\\":1,\\\"flags\\\":0,"
        "\\\"text_hash\\\":\\\"%s\\\",\\\"text_bytes\\\":%u,\\\"images\\\":[]}",
        pb_hex, ct_hex, th_hex, spec->text_len);
    (void)snprintf(txtlog_claim_buf, sizeof txtlog_claim_buf,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}]}}",
        txtlog_inner);
}

static bool txtlog_escape(unsigned char value) {
    return value == '"' || value == '\\';
}

static uint32_t txtlog_escape_len(unsigned char value) {
    if (txtlog_escape(value)) return 2u;
    return value < 0x20u ? 6u : 1u;
}

static uint32_t txtlog_put_escaped(char *out, uint32_t pos, unsigned char value) {
    static const char digits[] = "0123456789abcdef";
    if (txtlog_escape(value)) {
        out[pos] = '\\';
        out[pos + 1u] = (char)value;
        return pos + 2u;
    }
    if (value < 0x20u) {
        out[pos] = '\\';
        out[pos + 1u] = 'u';
        out[pos + 2u] = '0';
        out[pos + 3u] = '0';
        out[pos + 4u] = digits[(value >> 4u) & 0x0Fu];
        out[pos + 5u] = digits[value & 0x0Fu];
        return pos + 6u;
    }
    out[pos] = (char)value;
    return pos + 1u;
}

static uint32_t txtlog_wrap_reply(const char *text, uint32_t text_len, char *out, uint32_t cap) {
    static const char prefix[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    static const char suffix[] = "\"}],\"isError\":false}}";
    uint32_t pos = (uint32_t)(sizeof prefix - 1u);
    if (cap <= pos || text_len > cap || pos + text_len >= cap) return 0u;
    memcpy(out, prefix, pos);
    for (uint32_t index = 0u; index < text_len; index++) {
        unsigned char value = (unsigned char)text[index];
        uint32_t need = txtlog_escape_len(value);
        if (pos + need + (uint32_t)(sizeof suffix - 1u) >= cap) return 0u;
        pos = txtlog_put_escaped(out, pos, value);
    }
    memcpy(out + pos, suffix, sizeof suffix - 1u);
    return pos + (uint32_t)(sizeof suffix - 1u);
}

static bool txtlog_key_append(uint16_t *codes, uint32_t *count, uint32_t cap, uint16_t code) {
    if (*count >= cap) return false;
    codes[*count] = code;
    *count += 1u;
    return true;
}

static bool txtlog_want_char(uint16_t key_code, bool shift) {
    if (shift && !txtlog_key_append(txtlog_want_press, &txtlog_want_press_count, TXTLOG_KEY_MAX, GUEST_KEY_SHIFT)) {
        return false;
    }
    if (shift && !txtlog_key_append(txtlog_want_all, &txtlog_want_all_count, TXTLOG_KEY_MAX, GUEST_KEY_SHIFT)) {
        return false;
    }
    if (!txtlog_key_append(txtlog_want_press, &txtlog_want_press_count, TXTLOG_KEY_MAX, key_code)) return false;
    if (!txtlog_key_append(txtlog_want_all, &txtlog_want_all_count, TXTLOG_KEY_MAX, key_code)) return false;
    if (!txtlog_key_append(txtlog_want_all, &txtlog_want_all_count, TXTLOG_KEY_MAX, key_code)) return false;
    if (shift) return txtlog_key_append(txtlog_want_all, &txtlog_want_all_count, TXTLOG_KEY_MAX, GUEST_KEY_SHIFT);
    return true;
}

static bool txtlog_want_build(void) {
    size_t length = strlen(txtlog_text_value);
    txtlog_want_all_count = 0u;
    txtlog_want_press_count = 0u;
    for (size_t index = 0u; index < length; index++) {
        uint16_t key_code = 0u;
        bool shift = false;
        uint32_t code_point = (uint32_t)(unsigned char)txtlog_text_value[index];
        if (!cbind_ascii_key(code_point, &key_code, &shift)) return false;
        if (!txtlog_want_char(key_code, shift)) return false;
    }
    return true;
}

static bool txtlog_sequence_bytes(const uint16_t *codes, uint32_t count, unsigned char *out,
                                  uint32_t *out_len) {
    if (count * 2u > TXTLOG_KEY_MAX * 2u) return false;
    for (uint32_t index = 0u; index < count; index++) {
        uint16_t value = codes[index];
        memcpy(out + (size_t)index * 2u, &value, sizeof value);
    }
    *out_len = count * 2u;
    return true;
}

static bool txtlog_sequence_contains(const uint16_t *haystack, uint32_t hay_count,
                                     const uint16_t *needle, uint32_t needle_count) {
    if (needle_count == 0u || hay_count < needle_count) return false;
    for (uint32_t start = 0u; start + needle_count <= hay_count; start++) {
        uint32_t matched = 0u;
        while (matched < needle_count && haystack[start + matched] == needle[matched]) matched++;
        if (matched == needle_count) return true;
    }
    return false;
}

static bool txtlog_sequence_has_code(const uint16_t *codes, uint32_t count, uint16_t wanted) {
    for (uint32_t index = 0u; index < count; index++) {
        if (codes[index] == wanted) return true;
    }
    return false;
}

static bool txtlog_setup_live(void) {
    desk_kit_reset(&txtlog_kit, 1700000000);
    txtlog_kit.auto_answer_landmark = 1u;
    txtlog_kit.auto_answer_verifier = 1u;
    txtlog_kit.auto_answer_preview = 1u;
    txtlog_kit.auto_answer_readback = 1u;
    txtlog_kit.auto_rb_live = 1u;
    if (!desk_kit_start(&txtlog_kit)) return false;
    if (!desk_kit_configure_desk(&txtlog_kit)) return false;
    desk_kit_bring_qmp_up(&txtlog_kit);
    return desk_kit_run_turns(&txtlog_kit, 4u, 200u);
}

static bool txtlog_load_single_field_book(void) {
    memset(txtlog_steps, 0, sizeof txtlog_steps);
    txtlog_steps[0].kind = WORK_STEP_TYPE;
    txtlog_steps[0].cap_ticks = 200u;
    memcpy(txtlog_steps[0].text_ref, "title", 5u);
    txtlog_steps[1].kind = WORK_STEP_KEY;
    txtlog_steps[1].cap_ticks = 30u;
    txtlog_steps[1].key_code = GUEST_KEY_TAB;
    txtlog_steps[2].kind = WORK_STEP_CLICK;
    txtlog_steps[2].cap_ticks = 30u;
    txtlog_steps[2].flags = WORK_STEP_FLAG_SUBMIT;
    txtlog_steps[2].pos_x = 920u;
    txtlog_steps[2].pos_y = 660u;
    return desk_kit_load_custom_playbook(&txtlog_kit, txtlog_steps, 3u, 2u);
}

static void txtlog_queue_text_job(void) {
    static char wrapped[1024];
    uint32_t wrapped_len = txtlog_wrap_reply(
        txtlog_text_json, desk_kit_u32_of(strlen(txtlog_text_json), UINT32_MAX), wrapped, sizeof wrapped);
    desk_kit_queue_club(&txtlog_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, txtlog_claim_buf});
    desk_kit_queue_club_bytes(&txtlog_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, wrapped},
                              wrapped_len);
    desk_kit_queue_club(&txtlog_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, txtlog_ack_body});
}

static bool txtlog_drive_text_run(void) {
    for (uint32_t turn = 0u; turn < 400u; turn++) {
        uint32_t cbytes = 0u;
        const club_calls_state *club = desk_app_selector_state(&txtlog_kit.app, txtlog_kit.app.sel_club_calls, &cbytes);
        if (club != NULL && club_calls_get_counters(club)->reports_acked >= 1u) return true;
        if (!desk_kit_run_turns(&txtlog_kit, 1u, 500u)) return false;
    }
    return false;
}

static bool txtlog_run_typed_text(void) {
    uint8_t text_hash[32];
    txtlog_claim_spec spec;
    if (!sha256_of(txtlog_text_json, strlen(txtlog_text_json), text_hash)) return false;
    spec = (txtlog_claim_spec){text_hash, desk_kit_u32_of(strlen(txtlog_text_json), UINT32_MAX)};
    txtlog_build_claim(&spec);
    if (!txtlog_setup_live()) return false;
    if (!txtlog_load_single_field_book()) return false;
    txtlog_queue_text_job();
    return txtlog_drive_text_run();
}

static bool txtlog_log_read(void) {
    size_t got = 0u;
    simfs_read read = {txtlog_kit.scan_buf, sizeof txtlog_kit.scan_buf, &got};
    if (simfs_read_all(&txtlog_kit.data_fs, core_str_from_cstr("events.raw"), &read) != PORTS_KFS_OK) return false;
    if (got == 0u || got > sizeof txtlog_kit.scan_buf) return false;
    txtlog_log_bytes = desk_kit_u32_of(got, sizeof txtlog_kit.scan_buf);
    return true;
}

static bool txtlog_key_extract(uint16_t kind, const unsigned char *payload, uint32_t len,
                               txtlog_key_value *out_value) {
    if (kind == GUEST_GUESTMON_KEY) {
        if (len != 16u) return false;
        memcpy(&out_value->key_code, payload + 8u, sizeof out_value->key_code);
        out_value->pressed = payload[10];
        return true;
    }
    if (kind == GUEST_INPUT_KEY || kind == GUEST_DRIVER_KEY) {
        if (len != 16u) return false;
        memcpy(&out_value->key_code, payload + 12u, sizeof out_value->key_code);
        out_value->pressed = payload[14];
        return true;
    }
    if (kind == GUEST_INPUT_KEY_WANTED || kind == WORK_GUEST_KEY_WANTED) {
        if (len != 8u) return false;
        memcpy(&out_value->key_code, payload, sizeof out_value->key_code);
        out_value->pressed = 1u;
        return true;
    }
    return false;
}

static void txtlog_note_step(uint16_t kind) {
    if (kind == WORK_GUEST_BLOB_TYPE_WANTED && !txtlog_step_started) {
        txtlog_step_started = true;
        txtlog_step_open = true;
    }
    if (!txtlog_step_open) return;
    if (kind < TXTLOG_KIND_MAX) txtlog_step_counts[kind]++;
    if (kind == WORK_GUEST_INPUT_DONE) {
        txtlog_step_open = false;
        txtlog_step_ended = true;
    }
}

static void txtlog_note_key(uint16_t kind, const unsigned char *payload, uint32_t len) {
    txtlog_key_value value = {0};
    if (!txtlog_key_extract(kind, payload, len, &value)) return;
    if (txtlog_seen_all_count < TXTLOG_COLLECT_MAX) {
        txtlog_seen_all[txtlog_seen_all_count] = value.key_code;
        txtlog_seen_all_count++;
    }
    if (value.pressed != 0u && txtlog_seen_press_count < TXTLOG_COLLECT_MAX) {
        txtlog_seen_press[txtlog_seen_press_count] = value.key_code;
        txtlog_seen_press_count++;
    }
}

static void txtlog_log_note_record(uint16_t kind, const unsigned char *payload, uint32_t len) {
    txtlog_note_step(kind);
    if (kind == GUEST_GUESTMON_KEY) txtlog_guestmon_key_count++;
    if (desk_kit_has_raw(payload, len, txtlog_want_all_bytes, txtlog_want_all_byte_count) ||
        desk_kit_has_raw(payload, len, txtlog_want_press_bytes, txtlog_want_press_byte_count)) {
        txtlog_payload_leak = true;
    }
    txtlog_note_key(kind, payload, len);
}

static bool txtlog_log_scan(void) {
    uint64_t offset = RAWFILE_HEADER_BYTES;
    memset(txtlog_step_counts, 0, sizeof txtlog_step_counts);
    txtlog_seen_all_count = 0u;
    txtlog_seen_press_count = 0u;
    txtlog_guestmon_key_count = 0u;
    txtlog_payload_leak = false;
    txtlog_step_started = false;
    txtlog_step_open = false;
    txtlog_step_ended = false;
    while (offset + RAWFILE_FRAME_BYTES <= (uint64_t)txtlog_log_bytes) {
        rawfile_record record;
        uint64_t left = (uint64_t)txtlog_log_bytes - offset;
        if (!rawfile_parse(txtlog_kit.scan_buf + offset, desk_kit_u32_of((size_t)left, UINT32_MAX),
                           offset, &record)) {
            return false;
        }
        if (record.type == RAWFILE_EVENT || record.type == RAWFILE_RECEIVED) {
            txtlog_log_note_record(record.head.kind, record.payload, record.head.len);
        }
        offset += record.size;
    }
    return offset == (uint64_t)txtlog_log_bytes && txtlog_step_started && txtlog_step_ended;
}

static void txtlog_log_check_no_leak(ctest_t *test) {
    size_t value_len = strlen(txtlog_text_value);
    CHECK(test, !desk_kit_has_raw(txtlog_kit.scan_buf, txtlog_log_bytes, txtlog_text_value, value_len));
    CHECK(test, !txtlog_sequence_contains(txtlog_seen_all, txtlog_seen_all_count,
                                          txtlog_want_all, txtlog_want_all_count));
    CHECK(test, !txtlog_sequence_contains(txtlog_seen_press, txtlog_seen_press_count,
                                          txtlog_want_press, txtlog_want_press_count));
    CHECK(test, !txtlog_payload_leak);
    CHECK_EQ_U64(test, txtlog_guestmon_key_count, 0);
    CHECK(test, txtlog_sequence_has_code(txtlog_seen_all, txtlog_seen_all_count, GUEST_KEY_TAB));
}

static void txtlog_log_check_typed_step(ctest_t *test) {
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_INPUT_BLOB_TYPE_WANTED], 1);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_INPUT_BLOB_KEY], 84);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_DRIVER_BLOB_KEY], 84);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_GUESTMON_KEY], 0);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_INPUT_KEY], 0);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_DRIVER_KEY], 0);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_INPUT_SENT], 84);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_GUESTMON_DONE], 84);
    CHECK_EQ_U64(test, txtlog_step_counts[GUEST_INPUT_DONE], 1);
    CHECK_EQ_U64(test, txtlog_step_counts[WORK_GUEST_INPUT_DONE], 1);
}

static void t_desk_root_text_log_typed_text_stays_out_of_log(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(txtlog_text_value), 41);
    CHECK_EQ_U64(test, GUEST_GUESTMON_KEY, 4140);
    CHECK(test, txtlog_want_build());
    CHECK(test, txtlog_sequence_bytes(txtlog_want_all, txtlog_want_all_count, txtlog_want_all_bytes,
                                      &txtlog_want_all_byte_count));
    CHECK(test, txtlog_sequence_bytes(txtlog_want_press, txtlog_want_press_count, txtlog_want_press_bytes,
                                      &txtlog_want_press_byte_count));
    CHECK(test, txtlog_run_typed_text());
    CHECK(test, txtlog_log_read());
    CHECK(test, txtlog_log_scan());
    txtlog_log_check_no_leak(test);
    txtlog_log_check_typed_step(test);
}

CTEST_SUITE("desk_root_text_log",
            {"desk_root_text_log_typed_text_stays_out_of_log",
             t_desk_root_text_log_typed_text_stays_out_of_log})

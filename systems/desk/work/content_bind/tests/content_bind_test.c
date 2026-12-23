#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

typedef struct cbind_blob_slot {
    uint8_t hash[32];
    const unsigned char *bytes;
    uint32_t len;
    uint8_t used;
} cbind_blob_slot;

typedef struct cbind_bench {
    evtest_kit kit;
    cbind_blob_slot blobs[8];
    unsigned char area[131072];
    unsigned char scratch[CBIND_SCRATCH_BYTES];
    unsigned char journal[131072];
} cbind_bench;

enum {
    CBIND_BENCH_FOREIGN_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    CBIND_BENCH_FOREIGN_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    CBIND_BENCH_FOREIGN_MONITOR_DOWN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

static const ev_entry *const cbind_bench_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &guest_monitor_up_entry,
    &guest_monitor_down_entry,
};

static const ev_catalog cbind_bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = cbind_bench_foreign_entries,
    .entry_count = 3,
};

static const ev_kind_ref cbind_bench_inputs[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .entry = &work_club_config_set_entry},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .entry = &work_guest_console_locked_entry},
    {.kind = CBIND_BENCH_FOREIGN_UNLOCKED, .entry = &guest_console_unlocked_entry},
    {.kind = CBIND_BENCH_FOREIGN_MONITOR_UP, .entry = &guest_monitor_up_entry},
    {.kind = CBIND_BENCH_FOREIGN_MONITOR_DOWN, .entry = &guest_monitor_down_entry},
    {.kind = WORK_CLUB_JOB_CONTENT, .entry = &work_club_job_content_entry},
    {.kind = WORK_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = WORK_OUTCALL_ANSWERED_HEADERS, .entry = &outcall_answered_headers_entry},
    {.kind = WORK_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = WORK_OUTCALL_DONE, .entry = &outcall_done_entry},
    {.kind = WORK_MEDIA_STAGED, .entry = &work_media_staged_entry},
    {.kind = WORK_CLOCK_TICK, .entry = &clock_tick_entry},
};

static const unsigned char *cbind_bench_blob_fn(void *ctx, const unsigned char *hash, uint32_t *bytes) {
    cbind_bench *bench = ctx;
    for (uint32_t idx = 0u; idx < 8u; idx++) {
        if (bench->blobs[idx].used != 0u && memcmp(bench->blobs[idx].hash, hash, 32u) == 0) {
            *bytes = bench->blobs[idx].len;
            return bench->blobs[idx].bytes;
        }
    }
    *bytes = 0u;
    return NULL;
}

typedef struct cbind_blob_put {
    uint32_t slot;
    const void *ptr;
    uint32_t len;
    uint8_t *out_hash;
} cbind_blob_put;

static void cbind_bench_put_blob(cbind_bench *bench, const cbind_blob_put *put) {
    uint8_t digest[32];
    if (put->slot >= 8u || !sha256_of(put->ptr, put->len, digest)) return;
    bench->blobs[put->slot] = (cbind_blob_slot){.bytes = put->ptr, .len = put->len, .used = 1u};
    memcpy(bench->blobs[put->slot].hash, digest, 32u);
    if (put->out_hash != NULL) memcpy(put->out_hash, digest, 32u);
}

static const ev_bind cbind_bench_binds[] = {
    {0, WORK_CLOCK_TICK}, {1, WORK_CLOCK_WAKE}, {2, WORK_OUTCALL_WANT}, {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST_HEADERS}, {7, WORK_OUTCALL_ANSWERED_HEADERS},
    {8, CBIND_BENCH_FOREIGN_UNLOCKED}, {9, CBIND_BENCH_FOREIGN_MONITOR_UP}, {10, CBIND_BENCH_FOREIGN_MONITOR_DOWN},
};

static void cbind_bench_open(ctest_t *test, cbind_bench *bench) {
    static content_bind_state state;
    static const ev_instance inst = {.module = &content_bind_module, .state = &state,
                                     .state_bytes = sizeof state, .binds = cbind_bench_binds, .bind_count = 11};
    static const ev_subsystem subsys = {.name = "work", .catalog = &work_catalog,
                                        .instances = &inst, .instance_count = 1};
    evwire_report report;
    memset(&state, 0, sizeof state); memset(bench, 0, sizeof *bench);
    evtest_config cfg = {.system_name = "desk", .subsystem = &subsys, .foreign = &cbind_bench_foreign,
                         .module = "work.content_bind", .system_number = 8u, .area = bench->area,
                         .area_bytes = sizeof bench->area, .scratch = bench->scratch, .scratch_bytes = sizeof bench->scratch};
    evtest_kit_config extra = {.journal = bench->journal, .journal_bytes = sizeof bench->journal,
                               .step_bytes = 65536u, .inputs = cbind_bench_inputs,
                               .input_count = sizeof cbind_bench_inputs / sizeof cbind_bench_inputs[0],
                               .blobs = cbind_bench_blob_fn, .blob_context = bench};
    evtest_rc open_rc = evtest_kit_open(&bench->kit, &cfg, &extra, &report);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "ok");
    CHECK_EQ_U64(test, report.kind, 65535u);
    CHECK_EQ_U64(test, report.bytes, 0u);
    CHECK_EQ_I64(test, open_rc, EVTEST_OK);
}

static void cbind_bench_prime(ctest_t *test, cbind_bench *bench) {
    static unsigned char cfg_buf[128];
    const char host[] = "club.example";
    const char path[] = "/mcp";
    const char secret[] = "DESK_CLUB_TOKEN";
    work_club_config_set cfg = {.host_bytes = 12u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 5000u};
    guest_console_unlocked unl = {0};
    guest_monitor_up mon = {0};
    memcpy(cfg_buf, &cfg, sizeof cfg);
    memcpy(cfg_buf + sizeof cfg, host, 12u);
    memcpy(cfg_buf + sizeof cfg + 12u, path, 4u);
    memcpy(cfg_buf + sizeof cfg + 16u, secret, 15u);
    CHECK_EQ_I64(test, evtest_kit_start(&bench->kit, 1u, 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){WORK_CLUB_CONFIG_SET, sizeof cfg + 31u, cfg_buf, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){CBIND_BENCH_FOREIGN_UNLOCKED, sizeof unl, &unl, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){CBIND_BENCH_FOREIGN_MONITOR_UP, sizeof mon, &mon, 1000000, true}), EVTEST_OK);
}

static void cbind_bench_step_job(ctest_t *test, cbind_bench *bench, const work_club_job_content *job,
                                 const work_club_image_ref *images) {
    static unsigned char buf[sizeof *job + 4u * WORK_CLUB_IMAGE_REF_BYTES];
    uint32_t tail = (uint32_t)job->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    memcpy(buf, job, sizeof *job);
    if (tail > 0u) memcpy(buf + sizeof *job, images, tail);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_CLUB_JOB_CONTENT, sizeof *job + tail, buf, 2000000, true}), EVTEST_OK);
}

static uint64_t cbind_bench_find_last_kind(const evtest *bench, uint16_t want_kind, ev_head *out_head,
                                           const unsigned char **out_payload) {
    uint32_t count = evtest_output_count(bench);
    for (uint32_t idx = count; idx > 0u; idx--) {
        ev_head head;
        const unsigned char *ptr = NULL;
        if (evtest_output(bench, idx - 1u, &head, &ptr) && head.kind == want_kind) {
            if (out_head != NULL) *out_head = head;
            if (out_payload != NULL) *out_payload = ptr;
            return head.seq;
        }
    }
    return 0u;
}

static void cbind_bench_drive_fetch(ctest_t *test, cbind_bench *bench, uint32_t call_id,
                                    outcall_answered_headers *ans) {
    clock_tick tick = {0};
    outcall_go go_ev = {.starts = 1u, .call = call_id, .service = 2u, .operation = 1u, .budget_ms = 5000u};
    ev_head req_head = {0};
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_CLOCK_TICK, sizeof tick, &tick, 3000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_GO, sizeof go_ev, &go_ev, 3000000, true}), EVTEST_OK);
    CHECK(test, cbind_bench_find_last_kind(&bench->kit.bench, WORK_OUTCALL_REQUEST_HEADERS, &req_head, NULL) != 0u);
    ans->go_seq = req_head.cause;
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_ANSWERED_HEADERS, sizeof *ans, ans, 3000000, true}), EVTEST_OK);
}

static void t_cbind_ascii_set_and_untypeable_count(ctest_t *test) {
    uint32_t key_events = 0u;
    uint32_t bad = 0u;
    const char good[] = "Hello, World! 09~`@#$%^&*()_+{}|:\"<>?-=[]\\;',./";
    const unsigned char utf8_bad[] = {'H', 'i', ' ', 0xC3u, ' ', 0xE2u, 0x80u, 0xAEu, '\r', 0x7Fu, '\n', '\t'};
    CHECK(test, cbind_check_text((core_str_t){good, sizeof good - 1u}, &key_events, &bad));
    CHECK_EQ_U64(test, bad, 0u);
    CHECK_EQ_U64(test, key_events > 90u ? 1u : 0u, 1u);
    CHECK(test, !cbind_check_text((core_str_t){(const char *)utf8_bad, sizeof utf8_bad}, &key_events, &bad));
    CHECK_EQ_U64(test, bad, 6u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("title")), 1u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("event_url")), 9u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("other")), 0u);
    CHECK_EQ_U64(test, cbind_media_slot_of(core_str_from_cstr("image_4")), 4u);
    CHECK_EQ_U64(test, cbind_media_slot_of(core_str_from_cstr("image_5")), 0u);
}

static void t_cbind_parse_text_blob_and_key_lookup(ctest_t *test) {
    static unsigned char scratch[16384];
    static cbind_text_parsed parsed;
    const char json[] = "{\"title\":\"Hi!\",\"body_text\":\"A B\"}";
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    cbind_key_query query;
    CHECK(test, cbind_parse_text_blob((core_str_t){json, sizeof json - 1u}, scratch, sizeof scratch, &parsed));
    CHECK_EQ_U64(test, parsed.field_count, 2u);
    CHECK_EQ_U64(test, parsed.untypeable_count, 0u);
    CHECK_EQ_U64(test, parsed.fields[0].key_events, 10u);
    CHECK_EQ_U64(test, parsed.fields[1].key_events, 10u);
    query = (cbind_key_query){(const unsigned char *)(json + parsed.fields[0].offset), parsed.fields[0].length,
                              0u, scratch, sizeof scratch};
    CHECK(test, cbind_blob_key_at(&query, &key_code, &pressed));
    CHECK_EQ_U64(test, key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, pressed, 1u);
    query.key_index = 1u;
    CHECK(test, cbind_blob_key_at(&query, &key_code, &pressed));
    CHECK_EQ_U64(test, key_code, GUEST_KEY_H);
    CHECK_EQ_U64(test, pressed, 1u);
}

static void t_cbind_oversize_image_fails_before_fetch(ctest_t *test) {
    static cbind_bench bench;
    work_club_job_content job = {.lease_seq = 5u, .site_id = 1u, .image_count = 1u, .committed = 1u};
    work_club_image_ref img = {.byte_len = 1048577u};
    const unsigned char *ptr = NULL;
    work_club_fail_detail detail;
    job.job_id[0] = 1u;
    job.pub_id[0] = 2u;
    img.blob_hash[0] = 9u;
    cbind_bench_open(test, &bench);
    cbind_bench_prime(test, &bench);
    cbind_bench_step_job(test, &bench, &job, &img);
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_CLUB_FAIL_DETAIL, NULL, &ptr) != 0u);
    if (ptr == NULL) return;
    memcpy(&detail, ptr, sizeof detail);
    CHECK_EQ_U64(test, detail.fail_code, 4u);
    CHECK_EQ_U64(test, detail.blob_slot, 1u);
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_CONTENT_FAILED, NULL, NULL) != 0u);
    CHECK_EQ_U64(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_OUTCALL_WANT, NULL, NULL), 0u);
}

static bool cbind_bench_complete_fetch(ctest_t *test, cbind_bench *bench, uint32_t call_id, outcall_answered_headers *ans) {
    static outcall_result res;
    static outcall_done done;
    const unsigned char *ptr = NULL;
    ev_head head;
    bool saw_bound;
    cbind_bench_drive_fetch(test, bench, call_id, ans);
    saw_bound = cbind_bench_find_last_kind(&bench->kit.bench, WORK_CONTENT_BOUND, NULL, NULL) != 0u;
    CHECK(test, cbind_bench_find_last_kind(&bench->kit.bench, WORK_OUTCALL_RESULT, &head, &ptr) != 0u);
    if (ptr == NULL) return saw_bound;
    memcpy(&res, ptr, sizeof res);
    done = (outcall_done){.service = 2u, .operation = 1u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u, .call = call_id};
    memcpy(done.done_arg, res.done_arg, sizeof done.done_arg);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 3000000, true}), EVTEST_OK);
    return saw_bound;
}

static bool cbind_test_escape(unsigned char value) {
    return value == '"' || value == '\\';
}

static uint32_t cbind_test_escape_len(unsigned char value) {
    if (cbind_test_escape(value)) return 2u;
    return value < 0x20u ? 6u : 1u;
}

static uint32_t cbind_test_put_escaped(char *out, uint32_t pos, unsigned char value) {
    static const char digits[] = "0123456789abcdef";
    if (cbind_test_escape(value)) {
        out[pos] = '\\'; out[pos + 1u] = (char)value; return pos + 2u;
    }
    if (value < 0x20u) {
        out[pos] = '\\'; out[pos + 1u] = 'u'; out[pos + 2u] = '0'; out[pos + 3u] = '0';
        out[pos + 4u] = digits[(value >> 4u) & 0x0Fu]; out[pos + 5u] = digits[value & 0x0Fu]; return pos + 6u;
    }
    out[pos] = (char)value;
    return pos + 1u;
}

static uint32_t cbind_test_wrap_reply(const char *text, uint32_t text_len, char *out, uint32_t cap) {
    static const char prefix[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    static const char suffix[] = "\"}],\"isError\":false}}";
    uint32_t pos = (uint32_t)(sizeof prefix - 1u);
    if (cap <= pos || text_len > cap || pos + text_len >= cap) return 0u;
    memcpy(out, prefix, pos);
    for (uint32_t index = 0u; index < text_len; index++) {
        unsigned char value = (unsigned char)text[index];
        uint32_t need = cbind_test_escape_len(value);
        if (pos + need + (uint32_t)(sizeof suffix - 1u) >= cap) return 0u;
        pos = cbind_test_put_escaped(out, pos, value);
    }
    memcpy(out + pos, suffix, sizeof suffix - 1u);
    return pos + (uint32_t)(sizeof suffix - 1u);
}

static uint32_t cbind_test_wrap_refusal(const char *code, char *out, uint32_t cap) {
    int written = snprintf(out, cap, "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"%s\"}],\"isError\":true}}", code);
    return written > 0 && (uint32_t)written < cap ? (uint32_t)written : 0u;
}

typedef struct cbind_test_case {
    const char *job_text;
    uint32_t job_len;
    const char *envelope;
    uint32_t envelope_len;
    uint8_t expected_code;
} cbind_test_case;

static bool cbind_test_seed_text_job(work_club_job_content *job, outcall_answered_headers *ans,
                                     const char *text, uint32_t text_len) {
    memset(job, 0, sizeof *job); memset(ans, 0, sizeof *ans);
    job->lease_seq = 9u; job->site_id = 3u; job->text_bytes = text_len;
    job->has_text_blob = 1u; job->committed = 1u;
    job->job_id[0] = 3u; job->pub_id[0] = 4u;
    ans->status = 200u; ans->outcome = OUTCALL_OUTCOME_OK; ans->exchanged = 1u; ans->in_blob = 1u;
    return sha256_of(text, text_len, job->text_blob_hash);
}

static void cbind_test_run(ctest_t *test, const cbind_test_case *spec) {
    static cbind_bench bench;
    static work_club_job_content job;
    static outcall_answered_headers ans;
    cbind_blob_put put = {0u, spec->envelope, spec->envelope_len, NULL};
    bool saw_bound;
    CHECK(test, cbind_test_seed_text_job(&job, &ans, spec->job_text, spec->job_len));
    cbind_bench_open(test, &bench); cbind_bench_prime(test, &bench);
    cbind_bench_put_blob(&bench, &put);
    memcpy(ans.blob_hash, bench.blobs[0].hash, 32u);
    cbind_bench_step_job(test, &bench, &job, NULL);
    saw_bound = cbind_bench_complete_fetch(test, &bench, 1u, &ans);
    if (spec->expected_code == WORK_FAIL_NONE) {
        CHECK(test, saw_bound);
        return;
    }
    CHECK(test, !saw_bound);
    const unsigned char *ptr = NULL;
    work_club_fail_detail detail;
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_CLUB_FAIL_DETAIL, NULL, &ptr) != 0u && ptr != NULL);
    if (ptr != NULL) { memcpy(&detail, ptr, sizeof detail); CHECK_EQ_U64(test, detail.fail_code, spec->expected_code); }
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_CONTENT_FAILED, NULL, NULL) != 0u);
    CHECK_EQ_U64(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_CONTENT_BOUND, NULL, NULL), 0u);
}

static void cbind_test_run_wrapped(ctest_t *test, const char *job_text, const char *reply_text, uint8_t expected_code) {
    static char wrapped[CBIND_REPLY_BODY_MAX + 1];
    uint32_t reply_len = (uint32_t)strlen(reply_text);
    uint32_t wrapped_len = cbind_test_wrap_reply(reply_text, reply_len, wrapped, sizeof wrapped);
    cbind_test_case spec = {job_text, (uint32_t)strlen(job_text), wrapped, wrapped_len, expected_code};
    CHECK(test, wrapped_len > 0u);
    cbind_test_run(test, &spec);
}

static void cbind_test_run_raw(ctest_t *test, const char *job_text, const char *envelope, uint8_t expected_code) {
    cbind_test_case spec = {job_text, (uint32_t)strlen(job_text), envelope, (uint32_t)strlen(envelope), expected_code};
    cbind_test_run(test, &spec);
}

static void cbind_seed_fetch_job(work_club_job_content *job, outcall_answered_headers *ans, work_media_staged *staged,
                                 uint32_t text_len) {
    memset(job, 0, sizeof *job); memset(ans, 0, sizeof *ans); memset(staged, 0, sizeof *staged);
    job->lease_seq = 9u; job->text_bytes = text_len; job->site_id = 3u;
    job->has_text_blob = 1u; job->image_count = 1u; job->committed = 1u;
    job->job_id[0] = 3u; job->pub_id[0] = 4u;
    ans->status = 200u; ans->outcome = OUTCALL_OUTCOME_OK; ans->exchanged = 1u; ans->in_blob = 1u;
    staged->lease_seq = 9u; staged->succeeded = 1u; staged->image_count = 1u;
    staged->job_id[0] = 3u; staged->pub_id[0] = 4u;
}

static void t_cbind_fetch_text_and_image_then_stage_and_run(ctest_t *test) {
    static cbind_bench bench;
    static work_club_job_content job;
    static outcall_answered_headers ans;
    static work_media_staged staged;
    static char text_env[256], img_env[128];
    const char json[] = "{\"title\":\"Ok\"}";
    const char img_bytes[] = "PNGFAKE";
    work_club_image_ref img = {.byte_len = sizeof img_bytes - 1u};
    uint32_t text_env_len, img_env_len;
    cbind_blob_put put_text, put_img;
    text_env_len = cbind_test_wrap_reply(json, sizeof json - 1u, text_env, sizeof text_env);
    img_env_len = cbind_test_wrap_reply(img_bytes, sizeof img_bytes - 1u, img_env, sizeof img_env);
    CHECK(test, text_env_len > 0u && img_env_len > 0u);
    put_text = (cbind_blob_put){0u, text_env, text_env_len, NULL};
    put_img = (cbind_blob_put){1u, img_env, img_env_len, NULL};
    cbind_seed_fetch_job(&job, &ans, &staged, sizeof json - 1u);
    CHECK(test, sha256_of(json, sizeof json - 1u, job.text_blob_hash));
    CHECK(test, sha256_of(img_bytes, sizeof img_bytes - 1u, img.blob_hash));
    cbind_bench_open(test, &bench); cbind_bench_prime(test, &bench);
    cbind_bench_put_blob(&bench, &put_text); cbind_bench_put_blob(&bench, &put_img);
    cbind_bench_step_job(test, &bench, &job, &img);
    memcpy(ans.blob_hash, bench.blobs[0].hash, 32u);
    CHECK(test, cbind_bench_complete_fetch(test, &bench, 1u, &ans));
    memcpy(ans.blob_hash, bench.blobs[1].hash, 32u);
    CHECK(test, !cbind_bench_complete_fetch(test, &bench, 2u, &ans));
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_MEDIA_STAGE_WANTED, NULL, NULL) != 0u);
    CHECK_EQ_I64(test, evtest_kit_step(&bench.kit, &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 4000000, true}), EVTEST_OK);
    CHECK(test, cbind_bench_find_last_kind(&bench.kit.bench, WORK_RUN_WANTED, NULL, NULL) != 0u);
}

static void t_cbind_media_dir_and_reasons_pinned(ctest_t *test) {
    CHECK(test, cbind_media_dir_ok(core_str_from_cstr("/media")));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("media")));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("/media/")));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("/a/../b")));
    CHECK_EQ_STR(test, cbind_fail_reason_text(2u), "blob hash mismatch");
    CHECK_EQ_STR(test, cbind_fail_reason_text(6u), "text not typeable");
    CHECK_EQ_STR(test, cbind_fail_reason_text(8u), "media stage failed");
}

static void t_cbind_envelope_over_bound_fails_too_large(ctest_t *test) {
    static char padded[CBIND_REPLY_BODY_MAX + 1];
    static const char valid[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":false}}";
    cbind_test_case spec;
    memset(padded, ' ', sizeof padded);
    memcpy(padded, valid, sizeof valid - 1u);
    spec = (cbind_test_case){"{\"title\":\"Ok\"}", 14u, padded, CBIND_REPLY_BODY_MAX + 1u, WORK_FAIL_BLOB_TOO_LARGE};
    cbind_test_run(test, &spec);
}

static const char cbind_club_manual_desk_blob_answer[] =
    "{\"jsonrpc\":\"2.0\",\"id\":9,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"Manual and desk concert\"}],\"isError\":false}}";

static void t_cbind_club_manual_desk_blob_answer_bytes(ctest_t *test) {
    static unsigned char work[CBIND_REPLY_WORK_BYTES];
    cbind_reply_parsed parsed = {0};
    CHECK(test, cbind_parse_reply(core_str_from_cstr(cbind_club_manual_desk_blob_answer), work, sizeof work, &parsed));
    CHECK_EQ_U64(test, parsed.is_error, 0u);
    CHECK_EQ_U64(test, parsed.text.len, 23u);
    CHECK_EQ_MEM(test, parsed.text.ptr, 23u, "Manual and desk concert", 23u);
    cbind_test_run_raw(test, "Manual and desk concert", cbind_club_manual_desk_blob_answer, WORK_FAIL_BAD_CONTENT);
    CHECK_EQ_STR(test, cbind_fail_reason_text(WORK_FAIL_BAD_CONTENT), "bad content");
}

static void t_cbind_fetch_object_reply_and_escaped_text(ctest_t *test) {
    static const char object_text[] =
        "{\n\"title\":\"Q\\\"B\\\\C\",\t\"body_text\":\"A\\u0042\"\n}";
    cbind_test_run_wrapped(test, object_text, object_text, WORK_FAIL_NONE);
}

static void t_cbind_length_and_hash_mismatch_over_decoded_text(ctest_t *test) {
    cbind_test_run_wrapped(test, "{\"title\":\"Hello\"}", "{\"title\":\"Hell\"}", WORK_FAIL_BLOB_LEN_MISMATCH);
    cbind_test_run_wrapped(test, "{\"title\":\"Tear\"}", "{\"title\":\"Bear\"}", WORK_FAIL_BLOB_HASH_MISMATCH);
}

static void t_cbind_plain_text_and_bad_answers_fail_early(ctest_t *test) {
    static const char error_body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32000,\"message\":\"no\"}}";
    static const char malformed_body[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"bad\\q\"}]}}";
    cbind_test_run_wrapped(test, "plain text", "plain text", WORK_FAIL_BAD_CONTENT);
    CHECK_EQ_STR(test, cbind_fail_reason_text(WORK_FAIL_BAD_CONTENT), "bad content");
    cbind_test_run_raw(test, "{\"title\":\"Ok\"}", error_body, WORK_FAIL_BLOB_FETCH);
    cbind_test_run_raw(test, "{\"title\":\"Ok\"}", malformed_body, WORK_FAIL_BLOB_FETCH);
}

typedef struct cbind_test_refusal_row {
    const char *code;
    uint8_t fail_code;
    const char *reason;
} cbind_test_refusal_row;

static void t_cbind_refusals_map_each_code(ctest_t *test) {
    static const cbind_test_refusal_row rows[] = {
        {"not_found", WORK_FAIL_BLOB_MISSING, "blob missing"},
        {"lease_lost", WORK_FAIL_LEASE_LOST, "lease lost"},
        {"not_allowed", WORK_FAIL_BLOB_FETCH, "blob fetch failed"},
        {"job_unknown", WORK_FAIL_BLOB_FETCH, "blob fetch failed"},
        {"invalid_argument", WORK_FAIL_BLOB_FETCH, "blob fetch failed"},
        {"bad_content", WORK_FAIL_BAD_CONTENT, "bad content"},
        {"unavailable", WORK_FAIL_BLOB_FETCH, "blob fetch failed"}
    };
    char envelope[256];
    for (size_t index = 0u; index < sizeof rows / sizeof rows[0]; index++) {
        uint32_t envelope_len = cbind_test_wrap_refusal(rows[index].code, envelope, sizeof envelope);
        cbind_test_case spec = {"{\"title\":\"Ok\"}", 14u, envelope, envelope_len, rows[index].fail_code};
        CHECK(test, envelope_len > 0u);
        CHECK_EQ_U64(test, cbind_refusal_fail_code(core_str_from_cstr(rows[index].code)), rows[index].fail_code);
        CHECK_EQ_STR(test, cbind_fail_reason_text(rows[index].fail_code), rows[index].reason);
        cbind_test_run(test, &spec);
    }
}

CTEST_SUITE("content_bind",
            {"cbind_ascii_set_and_untypeable_count", t_cbind_ascii_set_and_untypeable_count},
            {"cbind_parse_text_blob_and_key_lookup", t_cbind_parse_text_blob_and_key_lookup},
            {"cbind_oversize_image_fails_before_fetch", t_cbind_oversize_image_fails_before_fetch},
            {"cbind_fetch_text_and_image_then_stage_and_run", t_cbind_fetch_text_and_image_then_stage_and_run},
            {"cbind_media_dir_and_reasons_pinned", t_cbind_media_dir_and_reasons_pinned},
            {"cbind_envelope_over_bound_fails_too_large", t_cbind_envelope_over_bound_fails_too_large},
            {"cbind_club_manual_desk_blob_answer_bytes", t_cbind_club_manual_desk_blob_answer_bytes},
            {"cbind_fetch_object_reply_and_escaped_text", t_cbind_fetch_object_reply_and_escaped_text},
            {"cbind_length_and_hash_mismatch_over_decoded_text", t_cbind_length_and_hash_mismatch_over_decoded_text},
            {"cbind_plain_text_and_bad_answers_fail_early", t_cbind_plain_text_and_bad_answers_fail_early},
            {"cbind_refusals_map_each_code", t_cbind_refusals_map_each_code})

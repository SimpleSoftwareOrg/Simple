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
    unsigned char scratch[32768];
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
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST}, {7, WORK_OUTCALL_ANSWERED},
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
                                    outcall_answered *ans) {
    clock_tick tick = {0};
    outcall_go go_ev = {.starts = 1u, .call = call_id, .service = 2u, .operation = 1u, .budget_ms = 5000u};
    ev_head req_head = {0};
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_CLOCK_TICK, sizeof tick, &tick, 3000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_GO, sizeof go_ev, &go_ev, 3000000, true}), EVTEST_OK);
    CHECK(test, cbind_bench_find_last_kind(&bench->kit.bench, WORK_OUTCALL_REQUEST, &req_head, NULL) != 0u);
    ans->go_seq = req_head.cause;
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_ANSWERED, sizeof *ans, ans, 3000000, true}), EVTEST_OK);
}

static void t_cbind_ascii_set_and_untypeable_count(ctest_t *test) {
    uint32_t key_events = 0u;
    uint32_t bad = 0u;
    const char good[] = "Hello, World! 09\n\t~`@#$%^&*()_+{}|:\"<>?-=[]\\;',./";
    const unsigned char utf8_bad[] = {'H', 'i', ' ', 0xC3u, 0xA9u, ' ', 0xD0u, 0x90u, '\r', 0x7Fu};
    CHECK(test, cbind_check_text((core_str_t){good, sizeof good - 1u}, &key_events, &bad));
    CHECK_EQ_U64(test, bad, 0u);
    CHECK_EQ_U64(test, key_events > 90u ? 1u : 0u, 1u);
    CHECK(test, !cbind_check_text((core_str_t){(const char *)utf8_bad, sizeof utf8_bad}, &key_events, &bad));
    CHECK_EQ_U64(test, bad, 4u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("title")), 1u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("event_url")), 9u);
    CHECK_EQ_U64(test, cbind_field_code_of(core_str_from_cstr("other")), 0u);
    CHECK_EQ_U64(test, cbind_media_slot_of(core_str_from_cstr("image_4")), 4u);
    CHECK_EQ_U64(test, cbind_media_slot_of(core_str_from_cstr("image_5")), 0u);
}

static void t_cbind_parse_text_blob_and_key_lookup(ctest_t *test) {
    static unsigned char scratch[16384];
    static cbind_text_parsed parsed;
    const char json[] = "{\"title\":\"Hi!\",\"body_text\":\"A\\nB\"}";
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

static void cbind_bench_complete_fetch(ctest_t *test, cbind_bench *bench, uint32_t call_id, outcall_answered *ans) {
    static outcall_result res;
    static outcall_done done;
    const unsigned char *ptr = NULL;
    ev_head head;
    cbind_bench_drive_fetch(test, bench, call_id, ans);
    if (call_id == 1u) CHECK(test, cbind_bench_find_last_kind(&bench->kit.bench, WORK_CONTENT_BOUND, NULL, NULL) != 0u);
    CHECK(test, cbind_bench_find_last_kind(&bench->kit.bench, WORK_OUTCALL_RESULT, &head, &ptr) != 0u);
    if (ptr == NULL) return;
    memcpy(&res, ptr, sizeof res);
    done = (outcall_done){.service = 2u, .operation = 1u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u, .call = call_id};
    memcpy(done.done_arg, res.done_arg, sizeof done.done_arg);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 3000000, true}), EVTEST_OK);
}

static void cbind_seed_fetch_job(work_club_job_content *job, outcall_answered *ans, work_media_staged *staged,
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
    static outcall_answered ans;
    static work_media_staged staged;
    const char json[] = "{\"title\":\"Ok\"}";
    const char img_bytes[] = "PNGFAKE";
    work_club_image_ref img = {.byte_len = sizeof img_bytes - 1u};
    cbind_blob_put put_text = {0u, json, sizeof json - 1u, job.text_blob_hash};
    cbind_blob_put put_img = {1u, img_bytes, sizeof img_bytes - 1u, img.blob_hash};
    cbind_seed_fetch_job(&job, &ans, &staged, sizeof json - 1u);
    cbind_bench_open(test, &bench); cbind_bench_prime(test, &bench);
    cbind_bench_put_blob(&bench, &put_text); cbind_bench_put_blob(&bench, &put_img);
    cbind_bench_step_job(test, &bench, &job, &img);
    memcpy(ans.blob_hash, job.text_blob_hash, 32u);
    cbind_bench_complete_fetch(test, &bench, 1u, &ans);
    memcpy(ans.blob_hash, img.blob_hash, 32u);
    cbind_bench_complete_fetch(test, &bench, 2u, &ans);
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

CTEST_SUITE("content_bind",
            {"cbind_ascii_set_and_untypeable_count", t_cbind_ascii_set_and_untypeable_count},
            {"cbind_parse_text_blob_and_key_lookup", t_cbind_parse_text_blob_and_key_lookup},
            {"cbind_oversize_image_fails_before_fetch", t_cbind_oversize_image_fails_before_fetch},
            {"cbind_fetch_text_and_image_then_stage_and_run", t_cbind_fetch_text_and_image_then_stage_and_run},
            {"cbind_media_dir_and_reasons_pinned", t_cbind_media_dir_and_reasons_pinned})

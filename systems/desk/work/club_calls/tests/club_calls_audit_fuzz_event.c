#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static club_calls_bench club_calls_audit_fuzz_bench;

static uint8_t club_calls_audit_fuzz_event_byte(const uint8_t *data, size_t size, size_t offset) {
    return offset < size ? data[offset] : 0u;
}

static void club_calls_audit_fuzz_event_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = club_calls_audit_fuzz_bench.time_us, .stored = true};
    (void)evtest_kit_step(&club_calls_audit_fuzz_bench.kit, &event);
}

static void club_calls_audit_fuzz_event_fill(unsigned char *out, size_t count, const uint8_t *data,
                                             size_t size) {
    for (size_t index = 0u; index < count; index++)
        out[index] = club_calls_audit_fuzz_event_byte(data, size, index);
}

static void club_calls_audit_fuzz_event_config(const uint8_t *data, size_t size) {
    work_club_config_set header = {0};
    unsigned char *buffer = club_calls_audit_fuzz_bench.work_buf;
    uint32_t tail_bytes;
    header.lease_renew_s = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 0u) * 32u;
    header.report_backoff_base_s = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 1u) * 4u;
    header.report_backoff_max_s = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 2u) * 16u;
    header.host_bytes = club_calls_audit_fuzz_event_byte(data, size, 3u);
    header.path_bytes = (uint16_t)(club_calls_audit_fuzz_event_byte(data, size, 4u) % 66u);
    header.secret_name_bytes = (uint16_t)(club_calls_audit_fuzz_event_byte(data, size, 5u) % 66u);
    header.budget_ms = (uint16_t)((uint32_t)club_calls_audit_fuzz_event_byte(data, size, 6u) * 64u);
    tail_bytes = (uint32_t)header.host_bytes + header.path_bytes + header.secret_name_bytes;
    memcpy(buffer, &header, sizeof header);
    club_calls_audit_fuzz_event_fill(buffer + sizeof header, tail_bytes, data, size);
    club_calls_audit_fuzz_event_step(WORK_CLUB_CONFIG_SET, buffer, (uint32_t)sizeof header + tail_bytes);
}

static void club_calls_audit_fuzz_event_hours(const uint8_t *data, size_t size) {
    work_site_hours_set event = {.start_min_utc = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 0u) * 8u),
                                 .end_min_utc = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 1u) * 8u),
                                 .enabled = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 2u) % 4u)};
    club_calls_audit_fuzz_event_step(WORK_SITE_HOURS_SET, &event, sizeof event);
}

static uint64_t club_calls_audit_fuzz_event_u64(const uint8_t *data, size_t size, size_t offset) {
    uint64_t value = club_calls_audit_fuzz_event_byte(data, size, offset);
    return value * UINT64_C(0x0101010101010101);
}

static void club_calls_audit_fuzz_event_job_claimed(const uint8_t *data, size_t size) {
    work_club_job_claimed event = {0};
    unsigned char *buffer = club_calls_audit_fuzz_bench.work_buf;
    uint32_t offset = (uint32_t)sizeof event;
    event.lease_seq = club_calls_audit_fuzz_event_u64(data, size, 0u);
    event.lease_end_utc = (int64_t)club_calls_audit_fuzz_event_u64(data, size, 1u);
    event.text_bytes = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 2u) * 64u;
    event.site_id = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 3u) * 257u);
    event.flags = club_calls_audit_fuzz_event_byte(data, size, 4u);
    event.image_count = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 5u) % 6u);
    club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.playbook_hash, WORK_CLUB_HASH_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.content_hash, WORK_CLUB_HASH_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.text_hash, WORK_CLUB_HASH_BYTES, data, size);
    memcpy(buffer, &event, sizeof event);
    for (uint8_t index = 0u; index < event.image_count; index++) {
        unsigned char *record = buffer + offset;
        uint32_t image_len = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 11u + index) * 131073u;
        memset(record, 0, WORK_CLUB_IMAGE_REF_BYTES);
        club_calls_audit_fuzz_event_fill(record, WORK_CLUB_HASH_BYTES, data, size);
        memcpy(record + WORK_CLUB_HASH_BYTES, &image_len, sizeof image_len);
        offset += WORK_CLUB_IMAGE_REF_BYTES;
    }
    club_calls_audit_fuzz_event_step(WORK_CLUB_JOB_CLAIMED, buffer, offset);
}

static void club_calls_audit_fuzz_event_job_content(const uint8_t *data, size_t size) {
    work_club_job_content event = {0};
    unsigned char *buffer = club_calls_audit_fuzz_bench.work_buf;
    uint32_t offset = (uint32_t)sizeof event;
    event.lease_seq = club_calls_audit_fuzz_event_u64(data, size, 0u);
    event.text_bytes = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 2u) * 64u;
    event.site_id = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 3u) * 257u);
    event.flags = club_calls_audit_fuzz_event_byte(data, size, 4u);
    event.has_text_blob = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 5u) % 3u);
    event.committed = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 6u) % 3u);
    event.image_count = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 7u) % 6u);
    club_calls_audit_fuzz_event_fill(event.job_id, WORK_CONTENT_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CONTENT_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.playbook_hash, WORK_CONTENT_HASH_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.content_hash, WORK_CONTENT_HASH_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.text_blob_hash, WORK_CONTENT_HASH_BYTES, data, size);
    memcpy(buffer, &event, sizeof event);
    for (uint8_t index = 0u; index < event.image_count; index++) {
        unsigned char *record = buffer + offset;
        uint32_t image_len = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 13u + index) * 131073u;
        memset(record, 0, WORK_CLUB_IMAGE_REF_BYTES);
        club_calls_audit_fuzz_event_fill(record, WORK_CLUB_HASH_BYTES, data, size);
        memcpy(record + WORK_CLUB_HASH_BYTES, &image_len, sizeof image_len);
        offset += WORK_CLUB_IMAGE_REF_BYTES;
    }
    club_calls_audit_fuzz_event_step(WORK_CLUB_JOB_CONTENT, buffer, offset);
}

static void club_calls_audit_fuzz_event_fail_detail(const uint8_t *data, size_t size) {
    work_club_fail_detail event = {.lease_seq = club_calls_audit_fuzz_event_u64(data, size, 0u),
                                   .untypeable_count = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 1u),
                                   .fail_code = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 2u) % 12u),
                                   .blob_slot = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 3u) % 7u)};
    club_calls_audit_fuzz_event_fill(event.job_id, WORK_CONTENT_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_step(WORK_CLUB_FAIL_DETAIL, &event, sizeof event);
}

static void club_calls_audit_fuzz_event_report_queued(const uint8_t *data, size_t size) {
    static const uint16_t url_choices[] = {0u, 1u, 31u, 32u, 255u, 256u, 511u, 512u, 513u, 768u};
    work_club_report_queued event = {0};
    unsigned char *buffer = club_calls_audit_fuzz_bench.work_buf;
    uint8_t count = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 0u) % 10u);
    uint32_t tail_bytes;
    event.lease_seq = club_calls_audit_fuzz_event_u64(data, size, 1u);
    event.result = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 2u) % 6u);
    event.stop_reason = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 3u) % 13u);
    event.submitted = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 4u) % 3u);
    event.bad_job = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 5u) % 3u);
    event.reason_detail = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 6u) % 8u);
    event.evidence_count = count;
    event.evidence_bytes = (uint16_t)((uint32_t)count * WORK_CLUB_HASH_BYTES);
    event.url_bytes = url_choices[club_calls_audit_fuzz_event_byte(data, size, 7u) % 10u];
    tail_bytes = (uint32_t)event.evidence_bytes + event.url_bytes;
    if (tail_bytes > WORK_CLUB_REPORT_TAIL_MAX) tail_bytes = WORK_CLUB_REPORT_TAIL_MAX;
    club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
    memcpy(buffer, &event, sizeof event);
    club_calls_audit_fuzz_event_fill(buffer + sizeof event, tail_bytes, data, size);
    club_calls_audit_fuzz_event_step(WORK_CLUB_REPORT_QUEUED, buffer, (uint32_t)sizeof event + tail_bytes);
}

static void club_calls_audit_fuzz_event_run_ended(const uint8_t *data, size_t size) {
    work_run_ended event = {.run_id = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 0u),
                            .last_step = (uint16_t)(club_calls_audit_fuzz_event_byte(data, size, 1u) % 66u),
                            .result = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 2u) % 5u),
                            .stop_reason = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 3u) % 13u),
                            .next_action = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 4u) % 4u)};
    club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
    club_calls_audit_fuzz_event_step(WORK_RUN_ENDED, &event, sizeof event);
}

static void club_calls_audit_fuzz_event_other(const uint8_t *data, size_t size, uint8_t kind) {
    if (kind == 0u) {
        work_run_wanted event = {.site_id = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 0u) * 257u),
                                 .flags = club_calls_audit_fuzz_event_byte(data, size, 1u)};
        club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.playbook_hash, WORK_CLUB_HASH_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.content_hash, WORK_CLUB_HASH_BYTES, data, size);
        club_calls_audit_fuzz_event_step(WORK_RUN_WANTED, &event, sizeof event);
    } else if (kind == 1u) {
        work_run_started event = {.run_id = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 0u),
                                  .step_count = (uint16_t)(club_calls_audit_fuzz_event_byte(data, size, 1u) % 66u),
                                  .site_id = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 2u) * 257u),
                                  .flags = club_calls_audit_fuzz_event_byte(data, size, 3u)};
        club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.playbook_hash, WORK_CLUB_HASH_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.content_hash, WORK_CLUB_HASH_BYTES, data, size);
        club_calls_audit_fuzz_event_step(WORK_RUN_STARTED, &event, sizeof event);
    } else if (kind == 2u) {
        work_run_stop_wanted event = {.lease_seq = club_calls_audit_fuzz_event_u64(data, size, 0u),
                                      .run_id = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 1u),
                                      .reason = (uint8_t)(1u + club_calls_audit_fuzz_event_byte(data, size, 2u) % 3u)};
        club_calls_audit_fuzz_event_fill(event.job_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_fill(event.pub_id, WORK_CLUB_ID_BYTES, data, size);
        club_calls_audit_fuzz_event_step(WORK_RUN_STOP_WANTED, &event, sizeof event);
    }
}

static void club_calls_audit_fuzz_event_refusal(const uint8_t *data, size_t size, uint8_t kind) {
    if (kind == 0u) {
        work_site_start_refused event = {.until_us = (int64_t)club_calls_audit_fuzz_event_u64(data, size, 0u),
                                         .run_id = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 1u),
                                         .reason = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 2u) % 8u),
                                         .stop_reason = (uint8_t)(club_calls_audit_fuzz_event_byte(data, size, 3u) % 13u)};
        event.site_key[0] = 1u;
        event.site_key[1] = 0u;
        club_calls_audit_fuzz_event_step(WORK_SITE_START_REFUSED, &event, sizeof event);
    } else {
        work_rejected event = {.run_id = (uint32_t)club_calls_audit_fuzz_event_byte(data, size, 0u),
                               .reason = (uint16_t)(club_calls_audit_fuzz_event_byte(data, size, 1u) * 257u),
                               .detail = (uint16_t)((uint16_t)club_calls_audit_fuzz_event_byte(data, size, 2u) * 257u)};
        club_calls_audit_fuzz_event_step(WORK_REJECTED, &event, sizeof event);
    }
}

static void club_calls_audit_fuzz_event_primary(const uint8_t *data, size_t size, uint8_t control) {
    switch (control % 5u) {
    case 0u: club_calls_audit_fuzz_event_config(data, size); break;
    case 1u: club_calls_audit_fuzz_event_hours(data, size); break;
    case 2u: club_calls_audit_fuzz_event_job_claimed(data, size); break;
    case 3u: club_calls_audit_fuzz_event_job_content(data, size); break;
    default: club_calls_audit_fuzz_event_fail_detail(data, size); break;
    }
}

static void club_calls_audit_fuzz_event_secondary(const uint8_t *data, size_t size, uint8_t control) {
    switch (control % 5u) {
    case 0u: club_calls_audit_fuzz_event_report_queued(data, size); break;
    case 1u: club_calls_audit_fuzz_event_run_ended(data, size); break;
    case 2u: club_calls_audit_fuzz_event_other(data, size, (uint8_t)((control / 5u) % 3u)); break;
    case 3u: club_calls_audit_fuzz_event_refusal(data, size, (uint8_t)((control / 5u) % 2u)); break;
    default: club_calls_audit_fuzz_event_run_ended(data, size); break;
    }
}

void club_calls_audit_fuzz_event(const uint8_t *data, size_t size, uint8_t control) {
    if (!club_calls_bench_open(&club_calls_audit_fuzz_bench)) abort();
    if ((control & 1u) == 0u) club_calls_audit_fuzz_event_primary(data, size, (uint8_t)(control / 2u));
    else club_calls_audit_fuzz_event_secondary(data, size, (uint8_t)(control / 2u));
}

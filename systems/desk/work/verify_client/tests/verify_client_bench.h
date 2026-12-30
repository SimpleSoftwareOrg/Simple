#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_TESTS_VERIFY_CLIENT_BENCH_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_TESTS_VERIFY_CLIENT_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum {
    VERIFY_CLIENT_BENCH_FOREIGN_UNLOCK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    VERIFY_CLIENT_BENCH_AREA_BYTES = 262144,
    VERIFY_CLIENT_BENCH_STEP_BYTES = 131072,
    VERIFY_CLIENT_BENCH_JOURNAL_BYTES = 524288,
    VERIFY_CLIENT_BENCH_BLOB_SLOTS = 4,
    VERIFY_CLIENT_BENCH_BLOB_BYTES = 4096,
    VERIFY_CLIENT_BENCH_ANSWER_BYTES = 8192,
    VERIFY_CLIENT_BENCH_SYSTEM = 8
};

typedef struct verify_client_bench_blob {
    uint8_t hash[WORK_HASH_BYTES];
    uint32_t bytes;
    uint8_t used;
    uint8_t reserved[3];
    unsigned char data[VERIFY_CLIENT_BENCH_BLOB_BYTES];
} verify_client_bench_blob;

typedef struct verify_client_bench {
    evtest_kit kit;
    verify_client_state client_state;
    verify_client_state client_initial;
    outcall_state outcall_state;
    outcall_state outcall_initial;
    ev_instance instances[2];
    ev_subsystem subsystem;
    _Alignas(8) unsigned char area[VERIFY_CLIENT_BENCH_AREA_BYTES];
    _Alignas(8) unsigned char scratch[VERIFY_CLIENT_SCRATCH_BYTES];
    _Alignas(8) unsigned char journal[VERIFY_CLIENT_BENCH_JOURNAL_BYTES];
    verify_client_bench_blob blobs[VERIFY_CLIENT_BENCH_BLOB_SLOTS];
    _Alignas(8) unsigned char answer[VERIFY_CLIENT_BENCH_ANSWER_BYTES];
    _Alignas(8) unsigned char pack[WORK_PLAYBOOK_LOADED_BYTES + WORK_PLAYBOOK_TAIL_MAX];
    int64_t time_us;
} verify_client_bench;

__attribute__((warn_unused_result)) const verify_client_codec *verify_client_bench_scripted_codec(void);
__attribute__((warn_unused_result)) bool verify_client_bench_open(verify_client_bench *bench, const verify_client_codec *codec);
__attribute__((warn_unused_result)) bool verify_client_bench_step(verify_client_bench *bench, uint16_t kind, const void *payload, uint32_t len);
void verify_client_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed);
void verify_client_bench_add_blob(verify_client_bench *bench, const void *data, uint32_t len,
                                  uint8_t out_hash[WORK_HASH_BYTES]);
typedef struct verify_client_bench_ask_spec {
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint8_t field_hash[WORK_HASH_BYTES];
    uint32_t run_id;
    uint16_t step_index;
    uint8_t question_code;
    uint8_t field_code;
    uint8_t preview;
    uint8_t reserved[3];
} verify_client_bench_ask_spec;

typedef struct verify_client_bench_answer_spec {
    uint64_t go_seq;
    const void *body;
    uint32_t body_len;
    uint16_t status;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t in_blob;
    uint8_t reserved[3];
} verify_client_bench_answer_spec;

__attribute__((warn_unused_result)) bool verify_client_bench_ask(verify_client_bench *bench, const verify_client_bench_ask_spec *spec);
__attribute__((warn_unused_result)) bool verify_client_bench_preview(verify_client_bench *bench, const verify_client_bench_ask_spec *spec);
__attribute__((warn_unused_result)) bool verify_client_bench_timeout_set(verify_client_bench *bench, uint32_t timeout_ticks);
__attribute__((warn_unused_result)) bool verify_client_bench_tick(verify_client_bench *bench, uint32_t missed);
__attribute__((warn_unused_result)) bool verify_client_bench_answered(verify_client_bench *bench, const verify_client_bench_answer_spec *spec);
__attribute__((warn_unused_result)) bool verify_client_bench_restart(verify_client_bench *bench, uint64_t starts);
__attribute__((warn_unused_result)) bool verify_client_bench_refold(verify_client_bench *bench);
__attribute__((warn_unused_result)) bool verify_client_bench_screen_checks(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                                                           const work_screen_check *records, uint16_t count);
__attribute__((warn_unused_result)) bool verify_client_bench_control_checks(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                                                            const work_control_check *records, uint16_t count);
__attribute__((warn_unused_result)) bool verify_client_bench_playbook_loaded(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                                                             const work_step *steps, uint16_t count);
__attribute__((warn_unused_result)) bool verify_client_bench_landmark_wanted(verify_client_bench *bench, uint64_t check_id, uint16_t site_id,
                                                                             const uint8_t playbook_hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool verify_client_bench_landmark_replied(verify_client_bench *bench, const uint8_t frame_hash[WORK_HASH_BYTES],
                                                                              uint16_t step_index, uint8_t answer_code);
__attribute__((warn_unused_result)) bool verify_client_bench_console_locked(verify_client_bench *bench);
__attribute__((warn_unused_result)) bool verify_client_bench_console_unlocked(verify_client_bench *bench);
__attribute__((warn_unused_result)) bool verify_client_bench_screen_refused(verify_client_bench *bench);
__attribute__((warn_unused_result)) bool verify_client_bench_work_tick(verify_client_bench *bench, uint32_t count);
__attribute__((warn_unused_result)) bool verify_client_bench_run_started(verify_client_bench *bench, uint32_t run_id,
                                                                         const uint8_t playbook_hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool verify_client_bench_framecheck_done(verify_client_bench *bench, uint64_t request_num, uint8_t outcome);
__attribute__((warn_unused_result)) bool verify_client_bench_screen_frame(verify_client_bench *bench, const uint8_t hash[WORK_HASH_BYTES], uint32_t byte_len);
__attribute__((warn_unused_result)) bool verify_client_bench_landmark_frame(verify_client_bench *bench, const uint8_t hash[WORK_HASH_BYTES],
                                                                            uint32_t byte_len);
__attribute__((warn_unused_result)) const verify_client_state *verify_client_bench_state(const verify_client_bench *bench);
__attribute__((warn_unused_result)) uint32_t verify_client_bench_output_count(const verify_client_bench *bench);
__attribute__((warn_unused_result)) bool verify_client_bench_output(const verify_client_bench *bench, uint32_t index, ev_head *head,
                                                                    const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t verify_client_bench_count_kind(const verify_client_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool verify_client_bench_find_last(const verify_client_bench *bench, uint16_t kind, ev_head *head,
                                                                       const unsigned char **payload);
__attribute__((warn_unused_result)) bool verify_client_bench_outputs_contain(const verify_client_bench *bench, const void *needle, size_t needle_bytes);

#endif

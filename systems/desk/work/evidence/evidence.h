#ifndef SYSTEMS_DESK_WORK_EVIDENCE_EVIDENCE_H
#define SYSTEMS_DESK_WORK_EVIDENCE_EVIDENCE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    EVIDENCE_MAX_RUNS = 256,
    EVIDENCE_MAX_FRAMES = 4096,
    EVIDENCE_MAX_EXCHANGES = 4096,
    EVIDENCE_MAX_PLAYBOOKS = 64,
    EVIDENCE_MAX_SWEEP_PER_TICK = 64
};

enum {
    EVIDENCE_ITEM_FRAME = 1,
    EVIDENCE_ITEM_VERIFY = 2
};

enum {
    EVIDENCE_FATE_UNKNOWN = 0,
    EVIDENCE_FATE_PRESENT = 1,
    EVIDENCE_FATE_REMOVED = 2
};

typedef struct evidence_run {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t approval_hash[WORK_HASH_BYTES];
    uint64_t first_seq;
    uint64_t last_seq;
    uint64_t tokens_in;
    uint64_t tokens_out;
    uint32_t run_id;
    uint32_t playbook_version;
    uint32_t frame_count;
    uint32_t exchange_count;
    uint32_t order_rank;
    uint8_t active;
    uint8_t used;
    uint8_t has_approval;
    uint8_t reserved[1];
} evidence_run;

typedef struct evidence_frame {
    uint8_t frame_hash[WORK_HASH_BYTES];
    int64_t captured_time_us;
    int64_t removed_time_us;
    uint64_t order_seq;
    uint32_t run_id;
    uint16_t step_index;
    uint8_t retention_class;
    uint8_t removed;
    uint8_t used;
    uint8_t reserved[7];
} evidence_frame;

typedef struct evidence_exchange {
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint64_t order_seq;
    uint64_t tokens_in;
    uint64_t tokens_out;
    uint32_t run_id;
    uint16_t step_index;
    uint8_t question_code;
    uint8_t answer_code;
    uint8_t answered;
    uint8_t used;
    uint8_t reserved[6];
} evidence_exchange;

typedef struct evidence_playbook {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint32_t version;
    uint16_t step_count;
    uint8_t has_classes;
    uint8_t used;
    uint8_t step_classes[WORK_STEPS_MAX];
} evidence_playbook;

typedef struct evidence_state {
    int64_t last_tick_time_us;
    uint32_t short_span_s;
    uint32_t keep_span_s;
    uint32_t active_run_id;
    uint32_t active_rb_run_id;
    uint32_t next_playbook_version;
    uint32_t next_run_order;
    uint32_t run_count;
    uint32_t frame_count;
    uint32_t exchange_count;
    uint32_t playbook_count;
    uint32_t wake_s;
    uint16_t current_step_index;
    uint8_t has_active_run;
    uint8_t has_active_rb;
    uint8_t has_tick_time;
    uint8_t reserved[3];
    evidence_run runs[EVIDENCE_MAX_RUNS];
    evidence_frame frames[EVIDENCE_MAX_FRAMES];
    evidence_exchange exchanges[EVIDENCE_MAX_EXCHANGES];
    evidence_playbook playbooks[EVIDENCE_MAX_PLAYBOOKS];
} evidence_state;

typedef struct evidence_run_info {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t approval_hash[WORK_HASH_BYTES];
    uint64_t first_seq;
    uint64_t last_seq;
    uint64_t tokens_in;
    uint64_t tokens_out;
    uint32_t run_id;
    uint32_t playbook_version;
    uint32_t frame_count;
    uint32_t exchange_count;
    uint8_t active;
    uint8_t has_approval;
    uint8_t reserved[6];
} evidence_run_info;

typedef struct evidence_item {
    uint8_t hash[WORK_HASH_BYTES];
    uint64_t order_seq;
    int64_t time_us;
    int64_t removed_time_us;
    uint64_t tokens_in;
    uint64_t tokens_out;
    uint16_t step_index;
    uint8_t kind;
    uint8_t retention_class;
    uint8_t removed;
    uint8_t question_code;
    uint8_t answer_code;
    uint8_t reserved[1];
} evidence_item;

typedef struct evidence_fate {
    int64_t removed_time_us;
    uint32_t run_id;
    uint16_t step_index;
    uint8_t status;
    uint8_t retention_class;
} evidence_fate;

__attribute__((warn_unused_result)) uint32_t evidence_pack_step_classes(const work_step_classes_set *header, const uint8_t *classes,
                                                                        unsigned char *buffer, uint32_t buffer_bytes);

__attribute__((warn_unused_result)) bool evidence_get_run(const evidence_state *state, uint32_t run_id, evidence_run_info *info);
__attribute__((warn_unused_result)) uint32_t evidence_list_run(const evidence_state *state, uint32_t run_id, evidence_item *items, uint32_t items_cap);
__attribute__((warn_unused_result)) bool evidence_newest_frame(const evidence_state *state, uint32_t run_id, uint8_t hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) evidence_fate evidence_hash_fate(const evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool evidence_run_tokens(const evidence_state *state, uint32_t run_id, uint64_t *tokens_in, uint64_t *tokens_out);
__attribute__((warn_unused_result)) uint32_t evidence_run_count(const evidence_state *state);
__attribute__((warn_unused_result)) uint32_t evidence_frame_count(const evidence_state *state);
__attribute__((warn_unused_result)) uint32_t evidence_exchange_count(const evidence_state *state);
__attribute__((warn_unused_result)) uint32_t evidence_short_span_s(const evidence_state *state);
__attribute__((warn_unused_result)) uint32_t evidence_keep_span_s(const evidence_state *state);

extern const ev_module evidence_module;

#endif

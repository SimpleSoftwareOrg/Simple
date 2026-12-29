#ifndef LIB_RT_EVLINK_TESTS_LINK_KIT_H
#define LIB_RT_EVLINK_TESTS_LINK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_GROUP_MAX = RAWFILE_MIN_GROUP_BYTES,
    KIT_AREA_BYTES = KIT_GROUP_MAX + RAWFILE_COMMIT_BYTES,
    KIT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    KIT_MAX_EVENTS = 512,
    KIT_PAYLOAD_MAX = 64,
    KIT_REFUSAL_BYTES = 32
};

typedef struct kit_event {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    uint64_t seq;
    uint64_t offset;
} kit_event;

typedef struct kit_host {
    rawfile file;
    rawfile_guard guard;
    evlink links;
    bool replay;
    bool bare;
    evlink_rc failure;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    kit_event events[KIT_MAX_EVENTS];
    uint32_t event_count;
    uint32_t pending_events;
    uint32_t used;
    uint32_t delivered;
    int64_t clock_us;
    bool timeless;
} kit_host;

typedef struct kit_received {
    uint16_t target;
    uint16_t kind;
    rawfile_origin origin;
    uint32_t len;
    int64_t time_us;
    unsigned char payload[KIT_PAYLOAD_MAX];
} kit_received;

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint16_t kind;
    uint16_t refusal_origin;
    uint32_t size;
    uint64_t seq;
    uint64_t offset;
    uint64_t group;
    rawfile_origin origin;
    int64_t time_us;
} kit_record;

typedef enum { KIT_OPEN = 1, KIT_EMIT, KIT_DELIVER, KIT_REFUSE, KIT_DRAIN } kit_operation;

typedef struct kit_step {
    kit_operation operation;
    uint16_t system;
    uint16_t kind;
    uint32_t count;
} kit_step;

__attribute__((warn_unused_result)) bool link_kit_start(void);
__attribute__((warn_unused_result)) simfs_t *link_kit_fs(void);
__attribute__((warn_unused_result)) uint64_t link_kit_file_size(void);
__attribute__((warn_unused_result)) bool evlink_kit_read(uint64_t offset, unsigned char *into, uint32_t count);
__attribute__((warn_unused_result)) bool kit_flip_file_byte(uint64_t offset);
__attribute__((warn_unused_result)) bool kit_truncate_file(uint64_t size);
__attribute__((warn_unused_result)) const evplan *kit_plan(uint16_t slot, const ev_application *application);

__attribute__((warn_unused_result)) evlink_rc evlink_kit_walk(kit_host *host, const evplan *plan, bool replay);
__attribute__((warn_unused_result)) evlink_rc kit_write_open(kit_host *host);
__attribute__((warn_unused_result)) evlink_rc evlink_kit_open(kit_host *host, const evplan *plan);
__attribute__((warn_unused_result)) evlink_rc link_kit_replay(kit_host *host, const evplan *plan);
__attribute__((warn_unused_result)) rawfile_rc kit_create_import(kit_host *host);
__attribute__((warn_unused_result)) rawfile_rc kit_end_import(kit_host *host, uint16_t systems);

void kit_group_begin(kit_host *host);
__attribute__((warn_unused_result)) bool kit_group_event(kit_host *host, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool kit_group_refusal(kit_host *host, uint16_t system, uint16_t origin_number);
__attribute__((warn_unused_result)) bool kit_group_received(kit_host *host, const kit_received *received);
__attribute__((warn_unused_result)) bool kit_group_body(kit_host *host, rawfile_type type, const unsigned char *body, uint32_t bytes);
__attribute__((warn_unused_result)) rawfile_rc kit_group_commit(kit_host *host);

__attribute__((warn_unused_result)) rawfile_rc kit_emit(kit_host *host, uint16_t system, uint16_t kind, uint32_t count);
__attribute__((warn_unused_result)) rawfile_rc kit_refuse(kit_host *host, uint16_t system, uint16_t origin_number);
__attribute__((warn_unused_result)) rawfile_rc kit_deliver(kit_host *host, uint16_t target, uint32_t most);
__attribute__((warn_unused_result)) rawfile_rc evlink_kit_drain(kit_host *host);
__attribute__((warn_unused_result)) bool evlink_kit_run(kit_host *host, const evplan *plan, const kit_step *steps, uint32_t count);

void evlink_kit_payload(uint16_t system, uint64_t seq, unsigned char *payload, uint32_t len);
__attribute__((warn_unused_result)) uint32_t kit_event_len(uint64_t seq);
__attribute__((warn_unused_result)) int64_t kit_event_time(uint16_t system, uint64_t seq);
__attribute__((warn_unused_result)) kit_received kit_received_of(const kit_host *host, uint32_t event, uint16_t target, uint16_t kind);
__attribute__((warn_unused_result)) uint32_t evlink_kit_records(kit_record *records, uint32_t cap);

#endif

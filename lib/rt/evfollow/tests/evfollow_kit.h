#ifndef LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_KIT_H
#define LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    EVFOLLOW_KIT_GROUP_MAX = RAWFILE_MIN_GROUP_BYTES,
    EVFOLLOW_KIT_BUFFER_BYTES = EVFOLLOW_KIT_GROUP_MAX + RAWFILE_COMMIT_BYTES,
    EVFOLLOW_KIT_DATA_CAP = 4 * 1024 * 1024,
    EVFOLLOW_KIT_FILES = 8,
    EVFOLLOW_KIT_MAX_SEEN = 1024,
    EVFOLLOW_KIT_SYSTEM = 1,
    EVFOLLOW_KIT_OTHER_SYSTEM = 2,
    EVFOLLOW_KIT_KIND = 4097,
    EVFOLLOW_KIT_PAYLOAD = 32,
    EVFOLLOW_KIT_EVENT_BYTES = 80
};

typedef struct evfollow_kit_seen {
    uint64_t offset;
    uint64_t group;
    uint64_t seq;
    uint64_t origin_seq;
    uint64_t origin_offset;
    uint32_t size;
    uint32_t crc;
    uint32_t payload_length;
    uint16_t system;
    uint16_t origin_system;
    rawfile_type type;
    unsigned char payload[64];
} evfollow_kit_seen;

typedef struct evfollow_kit_list {
    evfollow_kit_seen items[EVFOLLOW_KIT_MAX_SEEN];
    uint32_t count;
    uint32_t refuse_at;
    uint32_t payload_sum;
} evfollow_kit_list;

typedef struct evfollow_kit_commit {
    uint32_t group_bytes;
    uint32_t records;
    uint64_t number;
    uint64_t value;
} evfollow_kit_commit;

__attribute__((warn_unused_result)) bool evfollow_kit_start(uint64_t seed);
void evfollow_kit_use(ports_kfs_t port);
__attribute__((warn_unused_result)) simfs_t *evfollow_kit_disk(void);
__attribute__((warn_unused_result)) ports_kfs_t evfollow_kit_port(void);
__attribute__((warn_unused_result)) ports_random_t evfollow_kit_random(void);
__attribute__((warn_unused_result)) core_str_t evfollow_kit_name(void);
__attribute__((warn_unused_result)) unsigned char *evfollow_kit_buffer(void);
__attribute__((warn_unused_result)) unsigned char *evfollow_kit_group(void);
__attribute__((warn_unused_result)) unsigned char *evfollow_kit_window(void);

__attribute__((warn_unused_result)) bool evfollow_kit_open_writer(rawfile *writer, rawfile_guard *guard);
__attribute__((warn_unused_result)) bool evfollow_kit_open_reader(evfollow *reader, const evfollow_place *from);
__attribute__((warn_unused_result)) rawfile_rc evfollow_kit_read_whole(evfollow_visit visit, rawfile_opened *opened);
__attribute__((warn_unused_result)) bool evfollow_kit_same_lists(const evfollow_kit_list *first, const evfollow_kit_list *second);
__attribute__((warn_unused_result)) evfollow_visit evfollow_kit_visit(evfollow_kit_list *list);
__attribute__((warn_unused_result)) bool evfollow_kit_record(void *context, const rawfile_record *record);
void evfollow_kit_fill_payload(unsigned char *into, uint64_t seq, uint32_t length);
__attribute__((warn_unused_result)) uint32_t evfollow_kit_put_event(unsigned char *where, uint32_t room, uint64_t seq, uint32_t length);
__attribute__((warn_unused_result)) uint32_t evfollow_kit_put_received(unsigned char *where, uint32_t room, const rawfile_origin *origin, uint32_t length);
__attribute__((warn_unused_result)) bool evfollow_kit_commit_events(rawfile *writer, uint64_t first_seq, uint32_t count, uint32_t length);
__attribute__((warn_unused_result)) bool evfollow_kit_append_raw(const unsigned char *bytes, uint32_t count);
__attribute__((warn_unused_result)) bool evfollow_kit_truncate(uint64_t size);
__attribute__((warn_unused_result)) uint64_t evfollow_kit_size(void);
__attribute__((warn_unused_result)) bool evfollow_kit_read_raw(uint64_t offset, unsigned char *into, uint32_t count);
__attribute__((warn_unused_result)) bool evfollow_kit_replace_raw(const unsigned char *bytes, uint32_t count);
__attribute__((warn_unused_result)) bool evfollow_kit_put_commit(unsigned char *where, const evfollow_kit_commit *fields);
__attribute__((warn_unused_result)) bool evfollow_kit_file_value(uint64_t *value);
__attribute__((warn_unused_result)) uint32_t evfollow_kit_group_crc(const unsigned char *group, uint32_t bytes);

#endif

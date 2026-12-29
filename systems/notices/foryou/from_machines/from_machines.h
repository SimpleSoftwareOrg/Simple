#ifndef SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_FROM_MACHINES_H
#define SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_FROM_MACHINES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/fillrule/fillrule.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"

enum {
    FROM_MACHINES_RAISE_MAX = sizeof(notice_raise) + NOTICE_TAIL_MOST,
    FROM_MACHINES_OVER_BYTES = sizeof(notice_over),
    FROM_MACHINES_PATH_MOST = 64,
    FROM_MACHINES_DISK_ROOT_MOST = 7
};

static const int64_t FROM_MACHINES_GROUP_US = 120000000;

typedef enum from_machines_result {
    FROM_MACHINES_NONE = 0,
    FROM_MACHINES_RAISE = 1,
    FROM_MACHINES_OVER = 2,
    FROM_MACHINES_REFUSED_ARG = 3,
    FROM_MACHINES_REFUSED_SOURCE = 4,
    FROM_MACHINES_REFUSED_FIELD = 5,
    FROM_MACHINES_REFUSED_LIMIT = 6,
    FROM_MACHINES_REFUSED_ROOM = 7
} from_machines_result;

typedef enum from_machines_work_state {
    FROM_MACHINES_WORK_UNKNOWN = 0,
    FROM_MACHINES_WORK_MOVED = 1,
    FROM_MACHINES_WORK_WAITS = 2
} from_machines_work_state;

typedef enum from_machines_resource {
    FROM_MACHINES_RESOURCE_UNKNOWN = 0,
    FROM_MACHINES_RESOURCE_PROCESSOR = 1,
    FROM_MACHINES_RESOURCE_MEMORY = 2,
    FROM_MACHINES_RESOURCE_DISK = 3,
    FROM_MACHINES_RESOURCE_NETWORK = 4
} from_machines_resource;

typedef enum from_machines_capacity_verdict {
    FROM_MACHINES_CAPACITY_UNKNOWN = 0,
    FROM_MACHINES_CAPACITY_ENOUGH = 1,
    FROM_MACHINES_CAPACITY_SHORT = 2
} from_machines_capacity_verdict;

typedef struct from_machines_meta {
    uint64_t source;
    uint32_t person;
    uint32_t project;
    uint32_t place;
    uint32_t holds_up;
    int64_t since_us;
    uint8_t source_system;
    bool holds_up_known;
} from_machines_meta;

typedef struct from_machines_out {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
} from_machines_out;

typedef struct from_machines_disk_fact {
    uint64_t full_s;
    const char *path;
    size_t path_len;
    uint32_t machine;
    uint8_t root;
    uint8_t verdict;
    bool gone;
} from_machines_disk_fact;

typedef struct from_machines_node_fact {
    nodework_node_changed event;
    uint8_t work_state;
} from_machines_node_fact;

typedef struct from_machines_proc_fact {
    proc_unknown event;
    uint64_t count;
    int64_t at_us;
    int64_t begin_us;
    uint32_t machine;
    bool machine_away;
} from_machines_proc_fact;

typedef struct from_machines_copies_fact {
    uint32_t list;
    uint32_t copies;
} from_machines_copies_fact;

typedef struct from_machines_capacity_fact {
    uint32_t in_days;
    uint8_t resource;
    uint8_t verdict;
    bool days_known;
} from_machines_capacity_fact;

void from_machines_subject_disk(uint32_t machine, uint8_t root, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_node(uint16_t node, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_proc(uint64_t run_id, uint64_t request_seq, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_proc_group(uint32_t machine, int64_t begin_us, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_copies(uint32_t list, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_capacity(uint8_t resource, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_warning(const resilience_warned *warned, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_act_unknown(const resilience_act_unknown *act, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_event_aside(const resilience_event_aside *aside, uint8_t subject[NOTICE_SUBJECT_BYTES]);
void from_machines_subject_empty_machine(const resilience_empty_machine *empty, uint8_t subject[NOTICE_SUBJECT_BYTES]);

__attribute__((warn_unused_result)) from_machines_result from_machines_disk(const from_machines_meta *meta, const from_machines_disk_fact *fact,
                                                                            from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_node_changed(const from_machines_meta *meta, const from_machines_node_fact *fact,
                                                                                    from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_proc_unknown(const from_machines_meta *meta, const from_machines_proc_fact *fact,
                                                                                    from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_copies(const from_machines_meta *meta, const from_machines_copies_fact *fact,
                                                                              from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_capacity(const from_machines_meta *meta, const from_machines_capacity_fact *fact,
                                                                                from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_event_aside(const from_machines_meta *meta, const resilience_event_aside *aside,
                                                                                   from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result from_machines_act_unknown(const from_machines_meta *meta, const resilience_act_unknown *act,
                                                                                   from_machines_out *out);

#endif

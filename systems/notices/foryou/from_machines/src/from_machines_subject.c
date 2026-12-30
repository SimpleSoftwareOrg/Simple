#include "systems/notices/foryou/from_machines/src/from_machines_internal.h"

#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/sha256/sha256.h"

enum { DISK_ROOT_AT = sizeof(uint64_t), PROC_REQUEST_AT = sizeof(uint64_t) };

enum {
    PROC_GROUP_MACHINE_AT = sizeof "lost_runs" - 1,
    PROC_GROUP_BEGIN_AT = PROC_GROUP_MACHINE_AT + sizeof(uint64_t),
    PROC_GROUP_KEY_LEN = PROC_GROUP_BEGIN_AT + sizeof(uint64_t)
};

enum {
    WARNING_ABOUT_AT = RESILIENCE_SET_BYTES,
    WARNING_LIST_AT = WARNING_ABOUT_AT + sizeof(uint64_t),
    WARNING_MACHINE_AT = WARNING_LIST_AT + sizeof(uint32_t),
    WARNING_WHAT_AT,
    WARNING_KEY_LEN = 32
};

enum {
    ACT_LIST_AT = sizeof(uint32_t),
    ACT_WRITER_AT = ACT_LIST_AT + sizeof(uint32_t),
    ACT_SYSTEM_AT = ACT_WRITER_AT + sizeof(uint32_t),
    ACT_STATE_AT = ACT_SYSTEM_AT + sizeof(uint16_t),
    ACT_SEQ_AT = 16,
    ACT_KEY_LEN = ACT_SEQ_AT + sizeof(uint64_t)
};

enum { EMPTY_BOOT_AT = sizeof(uint64_t), EMPTY_MACHINE_AT = EMPTY_BOOT_AT + sizeof(uint64_t), EMPTY_KEY_LEN };

static void copy_sha16(const uint8_t *key, size_t key_len, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    if (sha256_of(key, key_len, digest)) {
        memcpy(subject, digest, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
}

void from_machines_subject_disk(uint32_t machine, uint8_t root, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    core_store_le64(subject, machine);
    core_store_le32(subject + DISK_ROOT_AT, root);
}

void from_machines_subject_node(uint16_t node, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    core_store_le64(subject, node);
}

void from_machines_subject_proc(uint64_t run_id, uint64_t request_seq, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    core_store_le64(subject, run_id);
    core_store_le64(subject + PROC_REQUEST_AT, request_seq);
}

void from_machines_subject_proc_group(uint32_t machine, int64_t begin_us, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[PROC_GROUP_KEY_LEN];
    memcpy(key, "lost_runs", PROC_GROUP_MACHINE_AT);
    core_store_le64(key + PROC_GROUP_MACHINE_AT, machine);
    core_store_le64(key + PROC_GROUP_BEGIN_AT, (uint64_t)begin_us);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_copies(uint32_t list, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    core_store_le64(subject, list);
}

void from_machines_subject_capacity(uint8_t resource, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    core_store_le64(subject, resource);
}

void from_machines_subject_warning(const resilience_warned *warned, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[WARNING_KEY_LEN];
    if (warned == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    memcpy(key, warned->set, RESILIENCE_SET_BYTES);
    core_store_le64(key + WARNING_ABOUT_AT, warned->about);
    core_store_le32(key + WARNING_LIST_AT, warned->list);
    key[WARNING_MACHINE_AT] = warned->machine;
    key[WARNING_WHAT_AT] = warned->what;
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_act_unknown(const resilience_act_unknown *act, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[ACT_KEY_LEN];
    if (act == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    core_store_le32(key, act->cluster);
    core_store_le32(key + ACT_LIST_AT, act->list);
    core_store_le32(key + ACT_WRITER_AT, act->writer);
    core_store_le16(key + ACT_SYSTEM_AT, act->system);
    core_store_le64(key + ACT_SEQ_AT, act->seq);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_event_aside(const resilience_event_aside *aside, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[ACT_KEY_LEN];
    if (aside == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    core_store_le32(key, aside->cluster);
    core_store_le32(key + ACT_LIST_AT, aside->list);
    core_store_le32(key + ACT_WRITER_AT, aside->writer);
    core_store_le16(key + ACT_SYSTEM_AT, aside->system);
    key[ACT_STATE_AT] = aside->state;
    core_store_le64(key + ACT_SEQ_AT, aside->seq);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_empty_machine(const resilience_empty_machine *empty, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[EMPTY_KEY_LEN];
    if (empty == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    core_store_le64(key, empty->asked);
    core_store_le64(key + EMPTY_BOOT_AT, empty->boot);
    key[EMPTY_MACHINE_AT] = empty->machine;
    copy_sha16(key, sizeof key, subject);
}

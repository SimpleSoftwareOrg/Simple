#include "systems/notices/foryou/from_machines/src/from_machines_internal.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum {
    PROC_GROUP_TAG_LEN = 9,
    PROC_GROUP_KEY_LEN = PROC_GROUP_TAG_LEN + 16,
    WARNING_KEY_LEN = 32,
    ACT_KEY_LEN = 24,
    EMPTY_KEY_LEN = 17
};

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "little-endian layout required");

static void copy_sha16(const uint8_t *key, size_t key_len, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    if (sha256_of(key, key_len, digest)) {
        memcpy(subject, digest, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
}

void fm_put_u16_le(uint8_t *bytes, uint16_t value) {
    memcpy(bytes, &value, sizeof value);
}

void fm_put_u32_le(uint8_t *bytes, uint32_t value) {
    memcpy(bytes, &value, sizeof value);
}

void fm_put_u64_le(uint8_t *bytes, uint64_t value) {
    memcpy(bytes, &value, sizeof value);
}

void from_machines_subject_disk(uint32_t machine, uint8_t root, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    fm_put_u64_le(subject, machine);
    fm_put_u32_le(subject + 8, root);
}

void from_machines_subject_node(uint16_t node, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    fm_put_u64_le(subject, node);
}

void from_machines_subject_proc(uint64_t run_id, uint64_t request_seq, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    fm_put_u64_le(subject, run_id);
    fm_put_u64_le(subject + 8, request_seq);
}

void from_machines_subject_proc_group(uint32_t machine, int64_t begin_us, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[PROC_GROUP_KEY_LEN];
    memcpy(key, "lost_runs", PROC_GROUP_TAG_LEN);
    fm_put_u64_le(key + PROC_GROUP_TAG_LEN, machine);
    fm_put_u64_le(key + PROC_GROUP_TAG_LEN + 8, (uint64_t)begin_us);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_copies(uint32_t list, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    fm_put_u64_le(subject, list);
}

void from_machines_subject_capacity(uint8_t resource, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    fm_put_u64_le(subject, resource);
}

void from_machines_subject_warning(const resilience_warned *warned, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[WARNING_KEY_LEN];
    if (warned == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    memcpy(key, warned->set, RESILIENCE_SET_BYTES);
    fm_put_u64_le(key + 16, warned->about);
    fm_put_u32_le(key + 24, warned->list);
    key[28] = warned->machine;
    key[29] = warned->what;
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_act_unknown(const resilience_act_unknown *act, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[ACT_KEY_LEN];
    if (act == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    fm_put_u32_le(key, act->cluster);
    fm_put_u32_le(key + 4, act->list);
    fm_put_u32_le(key + 8, act->writer);
    fm_put_u16_le(key + 12, act->system);
    fm_put_u64_le(key + 16, act->seq);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_event_aside(const resilience_event_aside *aside, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[ACT_KEY_LEN];
    if (aside == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    memset(key, 0, sizeof key);
    fm_put_u32_le(key, aside->cluster);
    fm_put_u32_le(key + 4, aside->list);
    fm_put_u32_le(key + 8, aside->writer);
    fm_put_u16_le(key + 12, aside->system);
    key[14] = aside->state;
    fm_put_u64_le(key + 16, aside->seq);
    copy_sha16(key, sizeof key, subject);
}

void from_machines_subject_empty_machine(const resilience_empty_machine *empty, uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint8_t key[EMPTY_KEY_LEN];
    if (empty == NULL) {
        memset(subject, 0, NOTICE_SUBJECT_BYTES);
        return;
    }
    fm_put_u64_le(key, empty->asked);
    fm_put_u64_le(key + 8, empty->boot);
    key[16] = empty->machine;
    copy_sha16(key, sizeof key, subject);
}

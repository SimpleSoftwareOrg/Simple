#include "lib/base/core/buf.h"
#include "lib/fmt/boxask/boxask.h"
#include "lib/fmt/boxask/src/boxask_judge.h"

enum { LIST_WHOLE = 1000, LIST_TENTH = 100, LIST_TEN = 10 };

static const char *const list_walls[] = {
    "--cap-drop=ALL",
    "--security-opt=no-new-privileges",
    "--read-only",
    "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824",
};

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_word(core_buf_t *into, const char *flag, core_str_t value) {
    put(into, flag);
    core_buf_put_str(into, value);
    core_buf_put_char(into, '\0');
}

static void put_plain(core_buf_t *into, const char *word) {
    put_word(into, word, (core_str_t){0});
}

static void put_number(core_buf_t *into, const char *flag, uint64_t value) {
    put(into, flag);
    core_buf_put_u64(into, value);
    core_buf_put_char(into, '\0');
}

static void put_user(core_buf_t *into, const boxask *ask) {
    put(into, "--user=");
    core_buf_put_u64(into, ask->numbers[BOXASK_USER]);
    put(into, ":");
    core_buf_put_u64(into, ask->numbers[BOXASK_GROUP]);
    core_buf_put_char(into, '\0');
}

static void put_volume(core_buf_t *into, const boxask_folder *folder) {
    put(into, "--volume=");
    core_buf_put_str(into, folder->from);
    put(into, ":");
    put_word(into, "", folder->into);
}

static void put_volume_read(core_buf_t *into, const boxask_folder *folder) {
    put(into, "--volume=");
    core_buf_put_str(into, folder->from);
    put(into, ":");
    core_buf_put_str(into, folder->into);
    put_plain(into, ":ro");
}

static void put_scratch(core_buf_t *into, const boxask_start *start) {
    if (start->scratch_bytes == 0u) return;
    put(into, "--tmpfs=");
    core_buf_put_str(into, start->scratch);
    put(into, ":rw,exec,nosuid,nodev,size=");
    core_buf_put_u64(into, start->scratch_bytes);
    put_plain(into, ",mode=1777");
}

static void put_processor(core_buf_t *into, uint64_t thousandths) {
    put(into, "--cpus=");
    core_buf_put_u64(into, thousandths / LIST_WHOLE);
    put(into, ".");
    core_buf_put_u64(into, thousandths % LIST_WHOLE / LIST_TENTH);
    core_buf_put_u64(into, thousandths % LIST_TENTH / LIST_TEN);
    core_buf_put_u64(into, thousandths % LIST_TEN);
    core_buf_put_char(into, '\0');
}

static void put_disk(core_buf_t *into, const char *flag, core_str_t disk, uint64_t operations) {
    put(into, flag);
    core_buf_put_str(into, disk);
    put_number(into, ":", operations);
}

static void put_walls(core_buf_t *into, const boxask *ask, const boxask_start *start) {
    put_word(into, "--name=", ask->name);
    put_plain(into, "--label=boxask=1");
    put_user(into, ask);
    for (size_t index = 0; index < sizeof list_walls / sizeof list_walls[0]; index++) put_plain(into, list_walls[index]);
    put_plain(into, start->online ? "--network=bridge" : "--network=none");
    put_plain(into, "--env=HOME=/tmp/home");
}

static void put_folders(core_buf_t *into, const boxask *ask) {
    for (uint32_t index = 0; index < ask->folder_count; index++) {
        const boxask_folder *folder = &ask->folders[index];
        if (folder->writable) put_volume(into, folder);
        else put_volume_read(into, folder);
    }
    for (uint32_t index = 0; index < ask->socket_count; index++) put_volume_read(into, &ask->sockets[index]);
}

static void put_limits(core_buf_t *into, const boxask *ask, const boxask_policy *policy) {
    put_number(into, "--memory=", ask->numbers[BOXASK_MEMORY]);
    put_number(into, "--memory-swap=", ask->numbers[BOXASK_MEMORY]);
    put_plain(into, "--ulimit=core=0");
    put_processor(into, ask->numbers[BOXASK_PROCESSOR]);
    put_number(into, "--pids-limit=", ask->numbers[BOXASK_PROCESSES]);
    for (uint32_t index = 0; index < policy->disk_count; index++) {
        put_disk(into, "--device-read-iops=", policy->disks[index], ask->numbers[BOXASK_OPERATIONS]);
        put_disk(into, "--device-write-iops=", policy->disks[index], ask->numbers[BOXASK_OPERATIONS]);
    }
}

static void put_all(core_buf_t *into, const boxask *ask, const boxask_policy *policy) {
    const boxask_start *start = boxask_start_of(ask, policy);
    put_word(into, "", policy->client);
    put_plain(into, "run");
    put_plain(into, "--init");
    put_walls(into, ask, start);
    put_folders(into, ask);
    put_scratch(into, start);
    put_limits(into, ask, policy);
    put_word(into, "", ask->image);
    for (uint32_t index = 0; index < ask->command_count; index++) put_word(into, "", ask->command[index]);
}

boxask_refusal boxask_list(char list[BOXASK_LIST], size_t *used, const boxask *ask, const boxask_policy *policy) {
    boxask_refusal refusal = boxask_judge(ask, policy);
    core_buf_t into;
    *used = 0;
    list[0] = '\0';
    if (refusal != BOXASK_FINE || !core_buf_init(&into, list, BOXASK_LIST)) return refusal;
    put_all(&into, ask, policy);
    if (core_buf_overflow(&into)) {
        list[0] = '\0';
        return BOXASK_TOO_LONG;
    }
    *used = core_buf_len(&into);
    return BOXASK_FINE;
}

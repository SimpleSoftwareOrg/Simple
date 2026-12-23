#include "apps/factory/disk/disk_walk.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "apps/factory/disk/disk_open.h"

extern int32_t clock_gettime(int32_t clock_id, struct timespec *stamp);
extern int32_t nanosleep(const struct timespec *req, struct timespec *rem);
extern int64_t syscall(int64_t number, ...);
extern int32_t openat(int32_t dir_fd, const char *path, int32_t flags, ...);
extern int32_t fstatat(int32_t dir_fd, const char *path, struct stat *buf, int32_t flags);

enum {
    DISK_O_DIRECTORY = 00200000,
    DISK_O_NOFOLLOW = 00400000,
    DISK_O_CLOEXEC = 02000000,
    DISK_O_NONBLOCK = 00004000,
    DISK_AT_SYMLINK_NOFOLLOW = 0x100,
    DISK_CLOCK_MONOTONIC = 1,
    DISK_FLAG_TIME = 1,
    DISK_FLAG_DEPTH = 2,
    DISK_FLAG_UNREADABLE = 4,
    DISK_RECLEN_AT = 16,
    DISK_NAME_AT = 19,
    DISK_DIRENT_MIN = 20,
    DISK_BLOCK_BYTES = 512,
    DISK_PSI_BYTES = 256,
    DISK_MS_PER_SEC = 1000,
    DISK_NS_PER_MS = 1000000,
    DISK_US_PER_SEC = 1000000,
    DISK_NS_PER_US = 1000
};

typedef struct disk_walk_state_t {
    const disk_walk_cfg_t *cfg;
    disk_pace_t pace;
    disk_result_t *result;
    uint64_t root_dev;
    uint32_t top;
    uint32_t flags;
} disk_walk_state_t;

static uint64_t disk_real_now_ms(void *ctx) {
    struct timespec stamp;
    (void)ctx;
    if (clock_gettime(DISK_CLOCK_MONOTONIC, &stamp) != 0) {
        return 0u;
    }
    uint64_t secs = stamp.tv_sec > 0 ? (uint64_t)stamp.tv_sec : 0u;
    uint64_t nanos = stamp.tv_nsec > 0 ? (uint64_t)stamp.tv_nsec : 0u;
    return secs * DISK_MS_PER_SEC + nanos / DISK_NS_PER_MS;
}

static void disk_real_rest_ms(void *ctx, uint64_t millis) {
    struct timespec req;
    struct timespec rem;
    (void)ctx;
    req.tv_sec = (time_t)(millis / DISK_MS_PER_SEC);
    req.tv_nsec = (long)((millis % DISK_MS_PER_SEC) * DISK_NS_PER_MS);
    while (nanosleep(&req, &rem) != 0 && errno == EINTR) {
        req = rem;
    }
}

static uint32_t disk_real_pressure(void *ctx) {
    char text[DISK_PSI_BYTES];
    (void)ctx;
    int descriptor = open("/proc/pressure/io", O_RDONLY | DISK_O_CLOEXEC);
    if (descriptor < 0) {
        return 0u;
    }
    ssize_t got = read(descriptor, text, sizeof text);
    (void)close(descriptor);
    if (got <= 0) {
        return 0u;
    }
    return disk_pace_parse_pressure(text, (size_t)got);
}

const disk_walk_sys_t disk_walk_sys_real = {
    disk_real_now_ms,
    disk_real_rest_ms,
    disk_real_pressure,
};

const char *disk_walk_state_name(disk_state_t state) {
    if (state == DISK_LEAST_TIME) {
        return "least:time";
    }
    if (state == DISK_LEAST_DEPTH) {
        return "least:depth";
    }
    if (state == DISK_LEAST_UNREADABLE) {
        return "least:unreadable";
    }
    return "whole";
}

static uint64_t disk_add_sat(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

static int64_t disk_change_us(const struct stat *facts) {
    int64_t seconds = facts->st_mtime;
    if (seconds <= 0) {
        return 0;
    }
    if (seconds >= INT64_MAX / DISK_US_PER_SEC) {
        return INT64_MAX;
    }
    return seconds * DISK_US_PER_SEC + (int64_t)(facts->st_mtimensec / DISK_NS_PER_US);
}

static uint64_t disk_count_stat(disk_result_t *result, const struct stat *facts) {
    uint64_t blocks = facts->st_blocks > 0 ? (uint64_t)facts->st_blocks : 0u;
    uint64_t bytes = blocks > UINT64_MAX / DISK_BLOCK_BYTES ? UINT64_MAX : blocks * DISK_BLOCK_BYTES;
    if (!S_ISDIR(facts->st_mode) && facts->st_nlink > 1u) {
        bytes /= (uint64_t)facts->st_nlink;
    }
    result->bytes = disk_add_sat(result->bytes, bytes);
    result->entries = disk_add_sat(result->entries, 1u);
    int64_t change_us = disk_change_us(facts);
    if (change_us > result->newest_us) {
        result->newest_us = change_us;
    }
    return bytes;
}

static void disk_count_child_dir(disk_walk_state_t *walk, const struct stat *facts) {
    uint64_t bytes = disk_count_stat(walk->result, facts);
    disk_tag_add(&walk->cfg->room->frames[walk->top - 1u].tag, bytes);
}

static bool disk_read_tag_head(int file_fd, unsigned char *buf, size_t need) {
    size_t total = 0u;
    while (total < need) {
        ssize_t got = read(file_fd, buf + total, need - total);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            return false;
        }
        total += (size_t)got;
    }
    return true;
}

static bool disk_check_tag_fd(int file_fd, const struct stat *facts) {
    struct stat opened;
    unsigned char buf[DISK_TAG_SIG_LEN];
    if (fstat(file_fd, &opened) != 0 || !S_ISREG(opened.st_mode)) {
        return false;
    }
    if (opened.st_dev != facts->st_dev || opened.st_ino != facts->st_ino) {
        return false;
    }
    if (!disk_read_tag_head(file_fd, buf, sizeof buf)) {
        return false;
    }
    return disk_tag_is_signature(buf, sizeof buf);
}

static bool disk_is_tag_entry(int parent_fd, const char *name, const struct stat *facts) {
    if (strcmp(name, "CACHEDIR.TAG") != 0) {
        return false;
    }
    if (!S_ISREG(facts->st_mode) || facts->st_size < DISK_TAG_SIG_LEN) {
        return false;
    }
    int file_fd = openat(parent_fd, name, O_RDONLY | DISK_O_NOFOLLOW | DISK_O_CLOEXEC | DISK_O_NONBLOCK);
    if (file_fd < 0) {
        return false;
    }
    bool valid = disk_check_tag_fd(file_fd, facts);
    (void)close(file_fd);
    return valid;
}

static void disk_pop_frame(disk_walk_state_t *walk) {
    if (walk->top == 0u) {
        return;
    }
    walk->top--;
    disk_frame_t *child = &walk->cfg->room->frames[walk->top];
    (void)close((int)child->descriptor);
    if (walk->top > 0u) {
        disk_tag_fold(&walk->cfg->room->frames[walk->top - 1u].tag, &child->tag);
    }
}

static void disk_close_all(disk_walk_state_t *walk) {
    while (walk->top > 0u) {
        disk_pop_frame(walk);
    }
}

static bool disk_finish_rest(disk_walk_state_t *walk, uint64_t now, uint64_t rest) {
    const disk_walk_sys_t *sys = walk->cfg->sys;
    void *ctx = walk->cfg->ctx;
    bool stop = false;
    if (disk_pace_need_pressure(&walk->pace, now)) {
        disk_pace_set_pressure(&walk->pace, now, sys->pressure(ctx));
        rest = disk_pace_rest(&walk->pace, now, &stop);
    }
    if (stop) {
        walk->flags |= DISK_FLAG_TIME;
        return false;
    }
    sys->rest_ms(ctx, rest);
    disk_pace_resume(&walk->pace, sys->now_ms(ctx));
    return true;
}

static bool disk_pace_step(disk_walk_state_t *walk) {
    uint64_t now = walk->cfg->sys->now_ms(walk->cfg->ctx);
    bool stop = false;
    uint64_t rest = disk_pace_rest(&walk->pace, now, &stop);
    if (stop) {
        walk->flags |= DISK_FLAG_TIME;
        return false;
    }
    if (rest == 0u) {
        return true;
    }
    return disk_finish_rest(walk, now, rest);
}

static bool disk_fill_frame(disk_walk_state_t *walk, disk_frame_t *frame) {
    long got = syscall(SYS_getdents64, (int)frame->descriptor, frame->buffer, sizeof frame->buffer);
    if (got < 0) {
        if (errno != ENOENT) {
            walk->flags |= DISK_FLAG_UNREADABLE;
        }
        disk_pop_frame(walk);
        return false;
    }
    if (got == 0) {
        disk_pop_frame(walk);
        return false;
    }
    frame->pos = 0u;
    frame->len = (size_t)got;
    return true;
}

static bool disk_bad_dirent(disk_walk_state_t *walk) {
    walk->flags |= DISK_FLAG_UNREADABLE;
    disk_pop_frame(walk);
    return false;
}

static const char *disk_next_name(disk_walk_state_t *walk, disk_frame_t *frame) {
    size_t rem = frame->len - frame->pos;
    uint16_t reclen = 0u;
    if (rem < DISK_DIRENT_MIN) {
        (void)disk_bad_dirent(walk);
        return NULL;
    }
    memcpy(&reclen, frame->buffer + frame->pos + DISK_RECLEN_AT, sizeof reclen);
    if (reclen < DISK_DIRENT_MIN || reclen > rem) {
        (void)disk_bad_dirent(walk);
        return NULL;
    }
    const char *name = (const char *)(frame->buffer + frame->pos + DISK_NAME_AT);
    if (memchr(name, '\0', reclen - DISK_NAME_AT) == NULL || name[0] == '\0') {
        (void)disk_bad_dirent(walk);
        return NULL;
    }
    frame->pos += reclen;
    return name;
}

static void disk_push_frame(disk_walk_state_t *walk, int child_fd, uint64_t own_bytes) {
    disk_frame_t *frame = &walk->cfg->room->frames[walk->top];
    frame->descriptor = (int32_t)child_fd;
    frame->pos = 0u;
    frame->len = 0u;
    disk_tag_init(&frame->tag, own_bytes);
    walk->top++;
}

static void disk_enter_dir(disk_walk_state_t *walk, int parent_fd, const char *name, const struct stat *facts) {
    disk_child_t child;
    if (walk->top >= DISK_DEPTH_MAX) {
        disk_count_child_dir(walk, facts);
        walk->flags |= DISK_FLAG_DEPTH;
        return;
    }
    disk_open_t outcome = disk_open_child(parent_fd, name, facts, &child);
    if (outcome == DISK_OPEN_DONE) {
        uint64_t own_bytes = disk_count_stat(walk->result, &child.facts);
        disk_push_frame(walk, child.descriptor, own_bytes);
        return;
    }
    if (outcome == DISK_OPEN_CLOSED) {
        disk_count_child_dir(walk, facts);
    }
    if (disk_open_is_gap(outcome)) {
        walk->flags |= DISK_FLAG_UNREADABLE;
    }
}

static void disk_count_leaf(disk_walk_state_t *walk, int parent_fd, const char *name, const struct stat *facts) {
    uint64_t entry_bytes = disk_count_stat(walk->result, facts);
    disk_tag_frame_t *tag = &walk->cfg->room->frames[walk->top - 1u].tag;
    disk_tag_add(tag, entry_bytes);
    if (disk_is_tag_entry(parent_fd, name, facts)) {
        disk_tag_mark(tag);
    }
}

static void disk_handle_entry(disk_walk_state_t *walk, int parent_fd, const char *name) {
    struct stat facts;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return;
    }
    if (fstatat(parent_fd, name, &facts, DISK_AT_SYMLINK_NOFOLLOW) != 0) {
        if (errno != ENOENT) {
            walk->flags |= DISK_FLAG_UNREADABLE;
        }
        return;
    }
    if ((uint64_t)facts.st_dev != walk->root_dev) {
        return;
    }
    if (S_ISDIR(facts.st_mode)) {
        disk_enter_dir(walk, parent_fd, name, &facts);
        return;
    }
    disk_count_leaf(walk, parent_fd, name, &facts);
}

static disk_state_t disk_final_state(uint32_t flags) {
    if ((flags & DISK_FLAG_TIME) != 0u) {
        return DISK_LEAST_TIME;
    }
    if ((flags & DISK_FLAG_DEPTH) != 0u) {
        return DISK_LEAST_DEPTH;
    }
    if ((flags & DISK_FLAG_UNREADABLE) != 0u) {
        return DISK_LEAST_UNREADABLE;
    }
    return DISK_WHOLE;
}

static bool disk_open_root(disk_walk_state_t *walk, const char *path) {
    struct stat facts;
    int root_fd = open(path, O_RDONLY | DISK_O_DIRECTORY | DISK_O_NOFOLLOW | DISK_O_CLOEXEC);
    if (root_fd < 0) {
        return false;
    }
    if (fstat(root_fd, &facts) != 0 || !S_ISDIR(facts.st_mode)) {
        (void)close(root_fd);
        return false;
    }
    walk->root_dev = (uint64_t)facts.st_dev;
    disk_push_frame(walk, root_fd, disk_count_stat(walk->result, &facts));
    return true;
}

static void disk_walk_loop(disk_walk_state_t *walk) {
    while (walk->top > 0u) {
        disk_frame_t *frame = &walk->cfg->room->frames[walk->top - 1u];
        if (frame->pos >= frame->len && !disk_fill_frame(walk, frame)) {
            continue;
        }
        const char *name = disk_next_name(walk, frame);
        if (name == NULL) {
            continue;
        }
        disk_handle_entry(walk, (int)frame->descriptor, name);
        if (!disk_pace_step(walk)) {
            break;
        }
    }
}

void disk_walk_measure_high(const disk_walk_cfg_t *cfg, const char *path, disk_result_t *result, uint32_t pressure_high) {
    disk_walk_state_t walk = {.cfg = cfg, .result = result};
    result->bytes = 0u;
    result->rebuild = 0u;
    result->entries = 0u;
    result->newest_us = 0;
    result->state = DISK_LEAST_UNREADABLE;
    if (cfg == NULL || cfg->room == NULL || cfg->sys == NULL || path == NULL || !disk_open_root(&walk, path)) {
        return;
    }
    disk_pace_start(&walk.pace, cfg->sys->now_ms(cfg->ctx), cfg->limit_ms);
    disk_pace_set_high(&walk.pace, pressure_high);
    disk_walk_loop(&walk);
    disk_close_all(&walk);
    result->rebuild = walk.cfg->room->frames[0].tag.rebuild;
    if (result->rebuild > result->bytes) {
        result->rebuild = result->bytes;
    }
    result->state = disk_final_state(walk.flags);
}

void disk_walk_measure(const disk_walk_cfg_t *cfg, const char *path, disk_result_t *result) {
    disk_walk_measure_high(cfg, path, result, 0u);
}

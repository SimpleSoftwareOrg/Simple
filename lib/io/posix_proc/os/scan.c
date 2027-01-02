#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#include "lib/io/posix_proc/posix_proc.h"

enum {
    SCAN_DIRENT_BYTES = 128,
    SCAN_CHUNK_BYTES = 64,
    SCAN_PATH_BYTES = 32,
    SCAN_DECIMAL = 10,
    SCAN_PID_MAX = 4194304,
    SCAN_RECLEN_AT = 16,
    SCAN_NAME_AT = 19,
    SCAN_DIGIT_ZERO = 0x30,
    SCAN_DIGIT_NINE = 0x39
};

typedef struct scan_state_t {
    const char *tag;
    size_t tag_len;
    pproc_found_t *found;
    uint32_t capacity;
    uint32_t stored;
    int64_t count;
    int64_t own_group;
} scan_state_t;

typedef struct scan_match_t {
    const scan_state_t *state;
    pproc_found_t *entry;
    size_t pos;
    bool live;
    bool hit;
    bool done;
    bool long_value;
} scan_match_t;

static bool scan_number(const unsigned char *name, int64_t *pid) {
    int64_t value = 0;
    if (name[0] == '\0') {
        return false;
    }
    for (size_t index = 0; name[index] != '\0'; index++) {
        uint8_t digit = name[index];
        if (digit < SCAN_DIGIT_ZERO || digit > SCAN_DIGIT_NINE || value > SCAN_PID_MAX) {
            return false;
        }
        value = value * SCAN_DECIMAL + (digit - SCAN_DIGIT_ZERO);
    }
    *pid = value;
    return value > 0;
}

static void match_value(scan_match_t *match, uint8_t byte) {
    pproc_found_t *entry = match->entry;
    if (byte == '\0') {
        match->done = true;
        return;
    }
    if (entry->value_len + 1u >= PPROC_TAG_VALUE_MAX) {
        match->long_value = true;
        match->done = true;
        return;
    }
    memcpy(entry->value + entry->value_len, &byte, 1u);
    entry->value_len++;
}

static void match_byte(scan_match_t *match, uint8_t byte) {
    const scan_state_t *state = match->state;
    if (match->hit) {
        match_value(match, byte);
        return;
    }
    if (byte == '\0') {
        match->pos = 0;
        match->live = true;
        return;
    }
    if (match->live) {
        match->live = byte == (unsigned char)state->tag[match->pos];
        match->pos++;
        match->hit = match->live && match->pos == state->tag_len;
    }
}

static void environ_match(int64_t pid, scan_match_t *match) {
    char path[SCAN_PATH_BYTES];
    unsigned char chunk[SCAN_CHUNK_BYTES];
    (void)snprintf(path, sizeof path, "/proc/%lld/environ", (long long)pid);
    int descriptor = open(path, O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) {
        return;
    }
    while (!match->done) {
        ssize_t got = read(descriptor, chunk, sizeof chunk);
        if (got <= 0) {
            break;
        }
        for (size_t index = 0; index < (size_t)got && !match->done; index++) {
            match_byte(match, chunk[index]);
        }
    }
    (void)close(descriptor);
}

static void scan_note(scan_state_t *state, const pproc_found_t *entry) {
    for (uint32_t index = 0; index < state->stored; index++) {
        if (state->found[index].group == entry->group) {
            return;
        }
    }
    if (state->stored < state->capacity) {
        state->found[state->stored] = *entry;
        state->stored++;
    }
    state->count++;
}

static void scan_pid(scan_state_t *state, int64_t pid) {
    pproc_found_t entry;
    scan_match_t match = {.state = state, .entry = &entry, .live = true};
    int32_t number = 0;
    memset(&entry, 0, sizeof entry);
    environ_match(pid, &match);
    if (!match.hit || !pproc_int32_of(pid, &number)) {
        return;
    }
    if (match.long_value) {
        memset(entry.value, 0, sizeof entry.value);
        entry.value_len = 0;
    }
    pid_t group = getpgid(number);
    if (group <= 1 || (int64_t)group == state->own_group) {
        return;
    }
    entry.group = (int64_t)group;
    scan_note(state, &entry);
}

static void scan_block(scan_state_t *state, const unsigned char *buffer, size_t len) {
    size_t offset = 0;
    while (offset + SCAN_NAME_AT < len) {
        uint16_t length = 0;
        int64_t pid = 0;
        memcpy(&length, buffer + offset + SCAN_RECLEN_AT, sizeof length);
        if (length == 0u) {
            return;
        }
        if (scan_number(buffer + offset + SCAN_NAME_AT, &pid)) {
            scan_pid(state, pid);
        }
        offset += length;
    }
}

static int64_t scan_entries(scan_state_t *state, int descriptor) {
    unsigned char buffer[SCAN_DIRENT_BYTES] = {0};
    for (;;) {
        long got = syscall(SYS_getdents64, descriptor, buffer, sizeof buffer);
        if (got < 0) {
            return -(int64_t)errno;
        }
        if (got == 0) {
            return state->count;
        }
        scan_block(state, buffer, (size_t)got);
    }
}

int64_t pproc_scan_libc(void *ctx, const char *tag, pproc_found_t *found, uint32_t capacity) {
    (void)ctx;
    if (tag == NULL || tag[0] == '\0' || (found == NULL && capacity > 0u)) {
        return -(int64_t)EINVAL;
    }
    scan_state_t state = {.tag = tag, .tag_len = strlen(tag), .found = found, .capacity = capacity,
                          .own_group = (int64_t)getpgrp()};
    int descriptor = open("/proc", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (descriptor < 0) {
        return -(int64_t)errno;
    }
    int64_t result = scan_entries(&state, descriptor);
    (void)close(descriptor);
    return result;
}

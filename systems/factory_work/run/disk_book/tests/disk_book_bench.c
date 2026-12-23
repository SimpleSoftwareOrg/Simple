#include <string.h>

#include "systems/factory_work/run/disk_book/tests/disk_book_bench.h"

static unsigned char bench_free_buf[RUN_DISK_FREE_BYTES + RUN_DISK_PATH_MAX];
static unsigned char bench_size_buf[RUN_DISK_SIZE_BYTES + RUN_DISK_NAME_MAX];
static unsigned char bench_same_buf[RUN_DISK_SAME_BYTES + RUN_DISK_SAME_TAIL_MAX];

ev_head bench_head(int64_t time_us, uint32_t len) {
    ev_head head;
    (void)memset(&head, 0, sizeof head);
    head.len = len;
    head.time_us = time_us;
    return head;
}

ev_bytes bench_pack_free(const run_disk_free *event, const char *path) {
    uint32_t len = RUN_DISK_FREE_BYTES + (uint32_t)event->path_bytes;
    (void)memset(bench_free_buf, 0, sizeof bench_free_buf);
    (void)memcpy(bench_free_buf, event, RUN_DISK_FREE_BYTES);
    if (event->path_bytes > 0u && event->path_bytes <= RUN_DISK_PATH_MAX && path != NULL) {
        (void)memcpy(bench_free_buf + RUN_DISK_FREE_BYTES, path, event->path_bytes);
    }
    return (ev_bytes){.bytes = bench_free_buf, .len = len, .reserved = 0u};
}

ev_bytes bench_pack_size(const run_disk_size *event, const char *name) {
    uint32_t len = RUN_DISK_SIZE_BYTES + (uint32_t)event->name_bytes;
    (void)memset(bench_size_buf, 0, sizeof bench_size_buf);
    (void)memcpy(bench_size_buf, event, RUN_DISK_SIZE_BYTES);
    if (event->name_bytes > 0u && event->name_bytes <= RUN_DISK_NAME_MAX && name != NULL) {
        (void)memcpy(bench_size_buf + RUN_DISK_SIZE_BYTES, name, event->name_bytes);
    }
    return (ev_bytes){.bytes = bench_size_buf, .len = len, .reserved = 0u};
}

ev_bytes bench_pack_same(const uint64_t *numbers, uint32_t count) {
    run_disk_same rec;
    uint32_t idx;
    uint32_t len = RUN_DISK_SAME_BYTES;
    (void)memset(bench_same_buf, 0, sizeof bench_same_buf);
    (void)memset(&rec, 0, sizeof rec);
    rec.records = count;
    (void)memcpy(bench_same_buf, &rec, RUN_DISK_SAME_BYTES);
    for (idx = 0u; idx < count && idx < RUN_DISK_SAME_MAX; idx++) {
        (void)memcpy(bench_same_buf + len, &numbers[idx], RUN_DISK_SEEN_BYTES);
        len += RUN_DISK_SEEN_BYTES;
    }
    return (ev_bytes){.bytes = bench_same_buf, .len = len, .reserved = 0u};
}

static uint16_t bench_u16_len(const char *text) {
    uint16_t len = 0u;
    if (text == NULL) {
        return 0u;
    }
    while (text[len] != '\0' && len < UINT16_MAX) {
        len++;
    }
    return len;
}

void bench_add_root(disk_book *book, uint8_t root, const char *path, int64_t time_us) {
    run_disk_free rec;
    ev_bytes payload;
    ev_head head;
    (void)memset(&rec, 0, sizeof rec);
    rec.free = UINT64_C(100) * BENCH_GIB;
    rec.size = UINT64_C(500) * BENCH_GIB;
    rec.floor = UINT64_C(20) * BENCH_GIB;
    rec.path_bytes = bench_u16_len(path);
    rec.root = root;
    rec.state = RUN_DISK_STATE_WHOLE;
    rec.level = RUN_DISK_ENOUGH;
    payload = bench_pack_free(&rec, path);
    head = bench_head(time_us, payload.len);
    disk_book_on_free(book, &head, payload);
}

run_disk_size bench_whole_size(uint64_t number, uint8_t root, uint64_t bytes, const char *name) {
    run_disk_size rec;
    (void)memset(&rec, 0, sizeof rec);
    rec.number = number;
    rec.bytes = bytes;
    rec.entries = 10u;
    rec.newest_us = BENCH_EPOCH;
    rec.took_ms = 5000u;
    rec.name_bytes = bench_u16_len(name);
    rec.root = root;
    rec.state = RUN_DISK_STATE_WHOLE;
    rec.label = RUN_DISK_LABEL_UNKNOWN;
    return rec;
}

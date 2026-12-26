#include "tools/hwmeter/hwburn.h"

#include <stdio.h>
#include <string.h>

enum { HWBURN_PAGE = 4096, HWBURN_CHUNK = 65536, HWBURN_KIB = 1024, HWBURN_FILLED = 0xA5, HWBURN_TURNS = 20000, HWBURN_REST_MS = 2, HWBURN_LINGER_MS = 300 };
enum { HWBURN_SECOND_MS = 1000, HWBURN_FILE_MIB = 64 };

static void hwburn_turn(void) {
    for (volatile uint32_t turn = 0; turn < HWBURN_TURNS; turn++) {
    }
}

static bool hwburn_hold(const hwburn *burn, hwtruth *truth) {
    hwloop_now now;
    if (!burn->ops->now(burn->ctx, &now)) {
        return false;
    }
    truth->number[HWTRUTH_FULL_MS] = now.utc_ms;
    if (!burn->ops->wait_until(burn->ctx, now.steady_ms + burn->hold_ms) || !burn->ops->now(burn->ctx, &now)) {
        return false;
    }
    truth->number[HWTRUTH_END_MS] = now.utc_ms;
    return burn->ops->wait_until(burn->ctx, now.steady_ms + HWBURN_LINGER_MS);
}

static bool hwburn_step(const hwburn *burn, hwtruth_kind kind, int64_t *done) {
    if (kind == HWTRUTH_CPU) {
        hwburn_turn();
        return true;
    }
    *done += HWBURN_SECOND_MS;
    return burn->write(burn->file, burn->memory, HWBURN_MIB, (uint64_t)(*done / HWBURN_SECOND_MS % HWBURN_FILE_MIB) * HWBURN_MIB);
}

static bool hwburn_steady(const hwburn *burn, const hwloop_now *first, int64_t amount, hwtruth *truth) {
    hwloop_now now = *first;
    int64_t passed_ms = 0;
    int64_t done = 0;
    memset(burn->memory, HWBURN_FILLED, HWBURN_MIB);
    while (passed_ms < burn->hold_ms) {
        bool enough = done >= (passed_ms + 1) * amount;
        bool went = enough ? burn->ops->wait_until(burn->ctx, now.steady_ms + HWBURN_REST_MS) : hwburn_step(burn, truth->kind, &done);
        if (!went || !burn->ops->now(burn->ctx, &now)) {
            return false;
        }
        passed_ms = now.steady_ms - first->steady_ms;
        done = truth->kind == HWTRUTH_CPU ? now.self_us - first->self_us : done;
    }
    truth->number[HWTRUTH_FULL_MS] = first->utc_ms;
    truth->number[HWTRUTH_END_MS] = now.utc_ms;
    truth->number[HWTRUTH_AMOUNT] = done * (truth->kind == HWTRUTH_CPU ? 1 : HWBURN_KIB) / passed_ms;
    return true;
}

static bool hwburn_memory(const hwburn *burn, size_t size, hwtruth *truth) {
    int64_t bytes = 0;
    if (size > burn->memory_size) {
        return false;
    }
    memset(burn->memory, HWBURN_FILLED, size);
    if (!hwburn_hold(burn, truth)) {
        return false;
    }
    for (size_t place = 0; place < size; place += HWBURN_PAGE) {
        const volatile uint8_t *page = &burn->memory[place];
        bytes += *page == HWBURN_FILLED ? HWBURN_PAGE : 0;
    }
    truth->number[HWTRUTH_AMOUNT] = bytes / HWBURN_KIB;
    return true;
}

static bool hwburn_stream(const hwburn *burn, FILE *stream, size_t size, hwtruth *truth) {
    int64_t bytes = 0;
    size_t part = HWBURN_CHUNK;
    memset(burn->memory, HWBURN_FILLED, HWBURN_CHUNK);
    for (size_t written = 0; written < size && part == HWBURN_CHUNK; written += part) {
        part = fwrite(burn->memory, 1, HWBURN_CHUNK, stream);
    }
    if (part != HWBURN_CHUNK || fseek(stream, 0, SEEK_SET) != 0) {
        return false;
    }
    while (part == HWBURN_CHUNK) {
        part = fread(burn->memory, 1, HWBURN_CHUNK, stream);
        bytes += (int64_t)part;
    }
    truth->number[HWTRUTH_AMOUNT] = bytes / HWBURN_KIB;
    return ferror(stream) == 0 && hwburn_hold(burn, truth);
}

static bool hwburn_file(const hwburn *burn, size_t size, hwtruth *truth) {
    FILE *stream = burn->memory_size < HWBURN_CHUNK ? NULL : fopen(burn->path, "w+bx");
    bool done;
    if (stream == NULL) {
        return false;
    }
    done = remove(burn->path) == 0 && setvbuf(stream, NULL, _IONBF, 0) == 0 && hwburn_stream(burn, stream, size, truth);
    return fclose(stream) == 0 && done;
}

bool hwburn_run(const hwburn *burn, hwtruth_kind kind, uint64_t amount, hwtruth *truth) {
    hwloop_now first;
    *truth = (hwtruth){.kind = kind};
    if (amount == 0u || amount > (kind == HWTRUTH_CPU ? HWBURN_CPU_MAX : HWBURN_MIB_MAX) || !burn->ops->now(burn->ctx, &first)) {
        return false;
    }
    truth->number[HWTRUTH_START_MS] = first.utc_ms;
    if (kind == HWTRUTH_CPU || kind == HWTRUTH_DISK) {
        return burn->memory_size >= HWBURN_MIB && hwburn_steady(burn, &first, (int64_t)amount, truth);
    }
    return kind == HWTRUTH_MEMORY ? hwburn_memory(burn, (size_t)amount * HWBURN_MIB, truth) : hwburn_file(burn, (size_t)amount * HWBURN_MIB, truth);
}

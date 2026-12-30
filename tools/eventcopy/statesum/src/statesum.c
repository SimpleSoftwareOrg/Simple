#include "tools/eventcopy/statesum/statesum.h"

#include <stddef.h>
#include <string.h>

typedef struct statesum_link {
    uint8_t before[SHA256_BYTES];
    uint8_t piece[SHA256_BYTES];
    uint64_t system;
    uint64_t selector;
    uint64_t bytes;
} statesum_link;

static const char FILE_NAME[] = "events.raw";

static evreplay_config config_of(statesum *sum, const evhost_config *host, ports_kfs_t files) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = host->application;
    config.files = files;
    config.file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config.guard = &sum->guard;
    config.tables = host->tables;
    config.memory = host->memory.bytes;
    config.memory_bytes = host->memory.size;
    config.scratch = host->scratch;
    config.scratch_bytes = host->scratch_bytes;
    config.group_bytes = host->group_bytes;
    config.window_bytes = host->window_bytes;
    config.fold_only = true;
    return config;
}

static bool chain(statesum *sum, statesum_link *link, const void *bytes) {
    memcpy(link->before, sum->digest, sizeof link->before);
    return sha256_of(bytes, (size_t)link->bytes, link->piece) && sha256_of(link, sizeof *link, sum->digest);
}

static bool add_system(statesum *sum, uint16_t system) {
    statesum_link link;
    uint64_t next = evreplay_next_seq(&sum->replay, system);
    memset(&link, 0, sizeof link);
    link.system = system;
    link.selector = EVPLAN_NONE;
    link.bytes = sizeof next;
    if (!chain(sum, &link, &next)) return false;
    for (uint16_t selector = 0; selector < EVPLAN_NONE; selector++) {
        uint32_t size = 0;
        const void *bytes = evreplay_state(&sum->replay, system, selector, &size);
        if (bytes == NULL) break;
        link.selector = selector;
        link.bytes = size;
        if (!chain(sum, &link, bytes)) return false;
        sum->states++;
    }
    return true;
}

bool statesum_run(statesum *sum, const evhost_config *host, ports_kfs_t files) {
    evreplay_config config = config_of(sum, host, files);
    sum->guard.poisoned = false;
    sum->states = 0;
    memset(sum->digest, 0, sizeof sum->digest);
    if (evreplay_run(&sum->replay, &config, &sum->report) != EVREPLAY_SAME) return false;
    for (uint16_t system = 0; system < host->application->system_count; system++) {
        if (!add_system(sum, system)) return false;
    }
    return true;
}

static void put_figure(core_buf_t *line, const char *name, uint64_t value) {
    core_buf_put_str(line, core_str_from_cstr(name));
    core_buf_put_u64(line, value);
}

static void put_digest(core_buf_t *line, const uint8_t digest[SHA256_BYTES]) {
    static const char DIGITS[] = "0123456789abcdef";
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        core_buf_put_char(line, DIGITS[digest[index] >> 4]);
        core_buf_put_char(line, DIGITS[digest[index] & 15u]);
    }
}

bool statesum_say(const statesum *sum, core_buf_t *line) {
    put_figure(line, "records=", sum->report.records);
    put_figure(line, " torn=", sum->report.torn_bytes);
    put_figure(line, " skipped=", sum->report.skipped);
    put_figure(line, " states=", sum->states);
    core_buf_put_str(line, core_str_from_cstr(" digest="));
    put_digest(line, sum->digest);
    return !core_buf_overflow(line);
}

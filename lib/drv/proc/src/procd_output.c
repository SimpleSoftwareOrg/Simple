#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/proc/src/procd_internal.h"

static unsigned char *buffer_of(procd *driver, const procd_run *run, pproc_stream_t stream) {
    size_t slot = (size_t)(run - driver->runs);
    return driver->output[slot][stream];
}

static uint8_t cut_of(pproc_stream_t stream) {
    return stream == PPROC_STDOUT ? PROC_CUT_STDOUT : PROC_CUT_STDERR;
}

static void put_stream(procd *driver, procd_run *run, pproc_stream_t stream) {
    unsigned char hash[IO_HASH_BYTES];
    uint32_t len = run->out_used[stream];
    if (len == 0u) return;
    blobs_put_request put = {.system = driver->config.kinds.system, .kind = driver->config.kinds.blob_stored,
                             .source = IO_SOURCE_DRIVER, .stream = run->run_id,
                             .bytes = buffer_of(driver, run, stream), .len = len};
    if (!blobs_put(driver->config.store, &put, hash)) return;
    proc_output_stored record = {.run_id = run->run_id, .index = run->chunks[stream], .length = len,
                                 .stream = stream == PPROC_STDOUT ? PROC_STREAM_STDOUT : PROC_STREAM_STDERR};
    memcpy(record.hash, hash, PROC_HASH_BYTES);
    procd_emit(driver, driver->config.kinds.output_stored, &record, PROC_OUTPUT_STORED_BYTES);
    run->chunks[stream]++;
    run->out_used[stream] = 0;
    run->since_ms[stream] = 0;
}

static bool store_stream(procd *driver, procd_run *run, pproc_stream_t stream) {
    put_stream(driver, run, stream);
    return run->out_used[stream] == 0u;
}

static bool room_for(procd *driver, procd_run *run, pproc_stream_t stream) {
    if (run->out_used[stream] < PROCD_CHUNK_BYTES) return true;
    return store_stream(driver, run, stream);
}

static bool read_once(procd *driver, procd_run *run, pproc_stream_t stream, uint64_t now) {
    size_t got = 0;
    uint32_t used = run->out_used[stream];
    uint32_t room = PROCD_CHUNK_BYTES - used;
    pproc_buffer_t buffer = {buffer_of(driver, run, stream) + used, room};
    pproc_rc_t result = pproc_read(&run->proc, stream, buffer, &got);
    if (result == PPROC_AGAIN) return false;
    run->ended[stream] = result != PPROC_OK || got == 0u || got > room;
    if (result != PPROC_OK || got > room) run->truncated |= cut_of(stream);
    if (got > room) return false;
    if (got > 0u && used == 0u) run->since_ms[stream] = now;
    run->out_used[stream] = core_at_most_u32(used + got, PROCD_CHUNK_BYTES);
    run->out_bytes[stream] += got;
    driver->counts.output_bytes += got;
    return true;
}

void procd_read(procd *driver, procd_run *run, pproc_stream_t stream, uint64_t now) {
    for (uint32_t round = 0; round < PROCD_READ_BUDGET && !run->ended[stream]; round++) {
        if (!room_for(driver, run, stream) || !read_once(driver, run, stream, now)) return;
    }
}

static void due_stream(procd *driver, procd_run *run, pproc_stream_t stream, uint64_t now) {
    bool waiting = run->out_used[stream] > 0u && now - run->since_ms[stream] >= driver->config.flush_ms;
    if (waiting) put_stream(driver, run, stream);
}

void procd_due(procd *driver, procd_run *run, uint64_t now) {
    due_stream(driver, run, PPROC_STDOUT, now);
    due_stream(driver, run, PPROC_STDERR, now);
}

bool procd_store_all(procd *driver, procd_run *run) {
    bool out = store_stream(driver, run, PPROC_STDOUT);
    bool err = store_stream(driver, run, PPROC_STDERR);
    return out && err;
}

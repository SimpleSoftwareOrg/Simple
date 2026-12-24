#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/attemptfile/tests/attemptkit.h"
#include "lib/fmt/sha256/sha256.h"

static const size_t attemptkit_lengths[ATTEMPTKIT_RECORDS] = {ATTEMPTFILE_SPEC_BYTES, ATTEMPTFILE_STARTED_BYTES, ATTEMPTFILE_END_BYTES,
                                                              ATTEMPTFILE_CLOSED_BYTES};

size_t attemptkit_length(uint32_t record) {
    return attemptkit_lengths[record];
}

void attemptkit_sample(attemptkit_records *records) {
    const attemptfile_key key = {48213, 1, 2};
    memset(records, 0, sizeof *records);
    records->spec = (attemptfile_spec){.key = key, .job = 48000, .wall_limit_ms = 600000,
                                       .demand = {.memory_bytes = 5000000000, .disk_bytes = 9000000000, .network_bytes = 125000000,
                                                  .cpu_milli = 1500, .disk_operations = 300}};
    records->started = (attemptfile_started){.key = key, .boot = 0x1122334455667788};
    records->end = (attemptfile_end){.key = key, .cause = ATTEMPTFILE_CAUSE_EXIT, .code = -9, .cpu_ms = 12345, .peak_kib = 67890};
    for (uint32_t place = 0; place < ATTEMPTFILE_DIGEST_BYTES; place++) {
        records->spec.spec_digest[place] = (place + 1u) & UINT8_MAX;
        records->end.result_digest[place] = (place + 101u) & UINT8_MAX;
    }
    records->closed.floor = (attemptfile_key){7, 1, 2};
    records->closed.count = 3;
    records->closed.seqs[0] = 9;
    records->closed.seqs[1] = 11;
    records->closed.seqs[2] = UINT64_MAX;
}

bool attemptkit_write(attemptkit_file *file, const attemptkit_records *records, uint32_t record) {
    memset(file, 0, sizeof *file);
    file->len = attemptkit_lengths[record];
    switch (record) {
        case ATTEMPTKIT_SPEC:
            return attemptfile_spec_write(file->bytes, &records->spec);
        case ATTEMPTKIT_STARTED:
            return attemptfile_started_write(file->bytes, &records->started);
        case ATTEMPTKIT_END:
            return attemptfile_end_write(file->bytes, &records->end);
        default:
            return attemptfile_closed_write(file->bytes, &records->closed);
    }
}

bool attemptkit_read(const attemptkit_file *file, attemptkit_records *records, uint32_t record) {
    core_str_t text = {(const char *)file->bytes, file->len};
    memset(records, 0x5A, sizeof *records);
    switch (record) {
        case ATTEMPTKIT_SPEC:
            return attemptfile_spec_read(text, &records->spec);
        case ATTEMPTKIT_STARTED:
            return attemptfile_started_read(text, &records->started);
        case ATTEMPTKIT_END:
            return attemptfile_end_read(text, &records->end);
        default:
            return attemptfile_closed_read(text, &records->closed);
    }
}

bool attemptkit_seal(attemptkit_file *file) {
    size_t summed = file->len - SHA256_BYTES;
    return sha256_of(file->bytes, summed, file->bytes + summed);
}

bool attemptkit_zeros(const attemptkit_records *records, uint32_t record) {
    static const attemptkit_records zeros;
    switch (record) {
        case ATTEMPTKIT_SPEC:
            return memcmp(&records->spec, &zeros.spec, sizeof zeros.spec) == 0;
        case ATTEMPTKIT_STARTED:
            return memcmp(&records->started, &zeros.started, sizeof zeros.started) == 0;
        case ATTEMPTKIT_END:
            return memcmp(&records->end, &zeros.end, sizeof zeros.end) == 0;
        default:
            return memcmp(&records->closed, &zeros.closed, sizeof zeros.closed) == 0;
    }
}

#include <string.h>

#include "tools/lake/farmmake/src/farmmake_internal.h"
#include "tools/lake/farmmake/tests/farmmake_kit.h"

enum { SEED_BYTES = 8, TEXT_BYTES = 256, WORDS = 8, DAY_MS = 86400000 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t byte_at(const uint8_t *data, size_t size, size_t index) {
    return index < size ? data[index] : 0u;
}

static void check_day(const placereplay_jobs *jobs, uint32_t wanted) {
    uint64_t before_ms = 0;
    farmmake_kit_require(jobs->count == wanted && jobs->known[COSTBOOK_RUN] == wanted && jobs->known[COSTBOOK_PROCESSOR] == wanted);
    for (uint32_t index = 0; index < jobs->count; index++) {
        const placereplay_job *job = &jobs->rows[index];
        farmmake_kit_require(job->asked_ms >= before_ms && job->asked_ms < DAY_MS && job->end == PLACEREPLAY_EXIT && job->machine == 0);
        before_ms = job->asked_ms;
    }
}

static void check_files(const uint8_t *data, size_t size) {
    uint32_t machines = 1u + byte_at(data, size, SEED_BYTES) % FARMMAKE_MACHINES;
    uint32_t classes = 1u + byte_at(data, size, SEED_BYTES + 1) % FARMMAKE_CLASSES;
    uint32_t jobs = 1u + byte_at(data, size, SEED_BYTES + 2) % 64u;
    farmmake_request day = farmmake_kit_day(0, jobs, classes, byte_at(data, size, SEED_BYTES + 3) % 101u);
    const farmmake_kit_files *files;
    for (size_t index = 0; index < SEED_BYTES; index++) day.seed = day.seed << 8u | byte_at(data, size, index);
    files = farmmake_kit_read(0, &day, machines);
    farmmake_kit_require(files != NULL && files->machines.count == machines && files->classes.count == classes);
    if (files != NULL) check_day(&files->jobs, jobs);
}

static void check_request(const uint8_t *data, size_t size) {
    static char text[TEXT_BYTES];
    size_t length = size < sizeof text ? size : sizeof text - 1u;
    char *words[WORDS + 1] = {"farmmake"};
    farmmake_request request;
    int count = 1;
    memset(text, 0, sizeof text);
    if (length > 0) memcpy(text, data, length);
    for (size_t start = 0; start < length && count < WORDS; start += strlen(text + start) + 1u) words[count++] = text + start;
    if (farmmake_request_of(count, words, &request)) farmmake_kit_require(farmmake_is_allowed(&request));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_files(data, size);
    check_request(data, size);
    return 0;
}

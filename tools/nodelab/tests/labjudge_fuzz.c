#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/nodelab/labdigest.h"
#include "tools/nodelab/labjudge.h"

enum { FUZZ_BYTES = 65536, FUZZ_STEP = 4, FUZZ_LINES = 400, FUZZ_JOBS = 3, FUZZ_WITNESS = 5 };

static labjudge judge;
static char texts[2][FUZZ_BYTES];
static core_buf_t witness;
static core_buf_t list;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check(core_str_t notes, core_str_t records) {
    labverdict verdict = labjudge_texts(&judge, notes, records);
    require(verdict == LAB_UNREADABLE || (verdict == LAB_BROKEN) == (judge.faults > 0));
    require(verdict != LAB_GOOD || (judge.job_count > 0 && notes.len > 0));
    require(judge.job_count <= LAB_JOBS && judge.try_count <= LAB_TRIES && judge.kill_count <= LAB_KILLS);
}

static void put(core_buf_t *into, const char *words, uint64_t number) {
    core_buf_put_str(into, core_str_from_cstr(words));
    core_buf_put_u64(into, number);
}

static void put_key(core_buf_t *into, const char *words, const uint8_t *bytes) {
    put(into, words, 1);
    put(into, "-1-", bytes[1]);
    put(into, " ", 1u + bytes[2] % FUZZ_JOBS);
}

static void put_note(const uint8_t *bytes) {
    static const char *const words[] = {"start ", "end ", "twice ", "killed node=", "mortal "};
    uint32_t kind = bytes[0] % FUZZ_WITNESS;
    if (kind < 3) put_key(&witness, words[kind], bytes);
    if (kind == 0) put(&witness, " node=1 pid=1 at=", bytes[3]);
    if (kind == 1) put(&witness, " code=0 at=", bytes[3]);
    if (kind == 2) put(&witness, " node=", 1);
    if (kind >= 3) put(&witness, words[kind], 1u + bytes[2] % FUZZ_JOBS);
    if (kind == 3) put(&witness, " from=", bytes[3]);
    if (kind == 3) put(&witness, " to=", bytes[3] + 9u);
    core_buf_put_char(&witness, '\n');
}

static void put_record(const uint8_t *bytes, uint64_t number) {
    static const char *const ends[] = {" exit 0 counts ", " exit 0 extra ", " lost 0 extra ", " memory 137 counts "};
    char text[LAB_OUTPUT_BYTES];
    core_buf_t output;
    put(&list, "", number);
    if (bytes[0] % 4 == 0) put(&list, " placed ", 1u + bytes[2] % FUZZ_JOBS);
    if (bytes[0] % 4 == 0) put(&list, " node=", 1);
    if (bytes[0] % 4 == 1) put_key(&list, " not_started ", bytes);
    if (bytes[0] % 4 == 2) put(&list, " job_dropped ", 1u + bytes[2] % FUZZ_JOBS);
    if (bytes[0] % 4 == 3) {
        put_key(&list, " ended ", bytes);
        core_buf_put_str(&list, core_str_from_cstr(ends[bytes[3] % 4]));
        (void)core_buf_init(&output, text, sizeof text);
        put(&output, "job ", 1u + bytes[2] % FUZZ_JOBS);
        put(&output, " try 1-1-", bytes[1]);
        core_buf_put_char(&output, '\n');
        require(labdigest_of(core_buf_str(&output), &list));
    }
    core_buf_put_char(&list, '\n');
}

static void build(const uint8_t *data, size_t size) {
    require(core_buf_init(&witness, texts[0], FUZZ_BYTES) && core_buf_init(&list, texts[1], FUZZ_BYTES));
    for (uint32_t job = 1; job <= FUZZ_JOBS; job++) {
        put(&list, "", job);
        core_buf_put_str(&list, core_str_from_cstr(job == 2 ? " job_wanted exclusive " : " job_wanted pure "));
        for (uint32_t index = 0; index < LAB_DIGITS; index++) core_buf_put_char(&list, '0');
        core_buf_put_char(&list, '\n');
    }
    for (size_t line = 0; line < FUZZ_LINES && (line + 1) * FUZZ_STEP <= size; line++) {
        const uint8_t *bytes = data + line * FUZZ_STEP;
        if (bytes[0] % 2 == 0) put_note(bytes);
        if (bytes[0] % 2 == 1) put_record((const uint8_t[]){bytes[0] / 2u, bytes[1] % 16u, bytes[2], bytes[3]}, FUZZ_JOBS + 1u + line);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t half = size == 0 ? 0 : data[0] * size / UINT8_MAX;
    if (judge.log == NULL) judge.log = fopen("/dev/null", "w");
    require(judge.log != NULL);
    if (size == 0) return 0;
    check((core_str_t){(const char *)data, half}, (core_str_t){(const char *)data + half, size - half});
    build(data, size);
    check(core_buf_str(&witness), core_buf_str(&list));
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/agentrow/agentrow.h"

enum { FUZZ_HEAD = 7, FUZZ_VALUE = AGENTROW_VALUE_MAX + 8 };

typedef bool (*agentrow_fuzz_writer)(core_buf_t *into, const agentrow *row, const agentrow_job *job);

static const char fuzz_plain[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._/:-";
static char fuzz_values[4][FUZZ_VALUE];
static char fuzz_room[AGENTROW_LIST_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void agentrow_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t agentrow_fuzz_value(uint32_t which, uint8_t wish, const uint8_t *data, size_t size) {
    size_t length = wish % FUZZ_VALUE;
    for (size_t place = 0; place < length; place++) {
        uint8_t byte = size == 0u ? 'a' : data[(place + which) % size];
        fuzz_values[which][place] = (wish & 1u) == 0u ? fuzz_plain[byte % (sizeof fuzz_plain - 1u)] : (char)byte;
    }
    return (core_str_t){fuzz_values[which], length};
}

static uint32_t agentrow_fuzz_count(const char *const *list) {
    uint32_t count = 0;
    while (list[count] != NULL) {
        count++;
    }
    return count;
}

static void agentrow_fuzz_list(core_str_t list, uint32_t wanted) {
    uint32_t words = 0;
    for (size_t place = 0; place < list.len; place++) {
        words += list.ptr[place] == '\0' ? 1u : 0u;
        agentrow_fuzz_require(list.ptr[place] != '{' && list.ptr[place] != '$' && list.ptr[place] != '\n');
    }
    agentrow_fuzz_require(words == wanted && (list.len == 0u || list.ptr[list.len - 1u] == '\0'));
}

static void agentrow_fuzz_write(agentrow_fuzz_writer writer, const agentrow_job *job, const agentrow *row, size_t room) {
    const char *const *words = job->go_on ? row->go_on : row->start;
    core_buf_t into;
    memset(fuzz_room, 0x5A, sizeof fuzz_room);
    agentrow_fuzz_require(core_buf_init(&into, fuzz_room, room));
    if (writer(&into, row, job)) {
        agentrow_fuzz_require(core_buf_len(&into) < room || core_buf_len(&into) == 0u);
        agentrow_fuzz_list(core_buf_str(&into), agentrow_fuzz_count(writer == agentrow_words ? words : row->environment));
    } else {
        agentrow_fuzz_require(core_buf_len(&into) == 0u && !core_buf_overflow(&into));
    }
    agentrow_fuzz_require(fuzz_room[room] == 0x5A);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    agentrow_job job;
    const agentrow *row;
    size_t room;
    if (size < FUZZ_HEAD) {
        return 0;
    }
    job.brief = agentrow_fuzz_value(0, data[0], data + FUZZ_HEAD, size - FUZZ_HEAD);
    job.model = agentrow_fuzz_value(1, data[1], data + FUZZ_HEAD, size - FUZZ_HEAD);
    job.settings = agentrow_fuzz_value(2, data[2], data + FUZZ_HEAD, size - FUZZ_HEAD);
    job.session = agentrow_fuzz_value(3, data[3], data + FUZZ_HEAD, size - FUZZ_HEAD);
    job.go_on = (data[4] & 1u) != 0u;
    row = agentrow_at(data[4] % 3u);
    room = (data[5] * 256u + data[6]) % sizeof fuzz_room;
    agentrow_fuzz_write(agentrow_words, &job, row, room);
    agentrow_fuzz_write(agentrow_environment, &job, row, room);
    return 0;
}

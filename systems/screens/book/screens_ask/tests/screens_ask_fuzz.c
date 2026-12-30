#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

enum { ROOM = 4096, HEAD = 2, STEPS = 6 };

static const char *const ready[] = {
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"title\":\"One\"},\"made_from\":0,\"reason\":\"one\"}",
    "{\"kind\":\"page\",\"name\":\"stock\",\"document\":\"{}\",\"reason\":\"two\"}",
    "{\"number\":1,\"confirm\":true,\"seen\":0}",
    "{\"number\":2,\"confirm\":true,\"seen\":1}",
    "{\"kind\":\"block\",\"name\":\"month\"}",
    "{\"kind\":\"block\",\"name\":\"month\",\"number\":1}",
    "{\"kind\":\"block\",\"name\":\"month\",\"document\":{\"title\":\"Two\"},\"made_from\":1,\"reason\":\"three\"}",
    "{}",
};

static void require(bool holds) {
    if (!holds) abort();
}

static void send(uint8_t head, const char *arguments) {
    bool failed = false;
    uint16_t tool = head % SCREENS_TOOLS;
    uint32_t person = head / SCREENS_TOOLS % 4u;
    uint32_t next = screenbook_next_number(screens_bench_book());
    const char *reply = head >= 128u ? screens_bench_press(tool, arguments) : screens_bench_ask_as(person, tool, arguments);
    require(reply != NULL && strlen(reply) > 0);
    failed = screens_bench_failed();
    require(!failed || screens_bench_outputs() == 1u);
    require(!failed || screenbook_next_number(screens_bench_book()) == next);
    require(head >= 128u || person == BENCH_OWNER || person == BENCH_OTHER_OWNER || failed);
    require(screens_bench_book()->refused == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char arguments[ROOM + 1];
    require(screens_bench_reset());
    for (uint32_t step = 0; step < STEPS && size >= HEAD; step++) {
        uint8_t head = data[0];
        uint8_t which = data[1];
        data += HEAD;
        size -= HEAD;
        if (which < 192u) {
            send(head, ready[which % (sizeof ready / sizeof ready[0])]);
            continue;
        }
        size_t taken = size < ROOM ? size : ROOM;
        memcpy(arguments, data, taken);
        arguments[taken] = 0;
        send(head, arguments);
        break;
    }
    return 0;
}

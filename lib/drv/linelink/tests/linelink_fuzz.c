#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/linelink/tests/kit.h"

enum { OPERATIONS_MOST = 48, RAW_MOST = 64, CLIENTS_MOST = HOSTSIM_UNIX_CLIENTS - 2 };

enum { QUIET_TURNS = 60, SETTLE_TURNS = 400, ASKED_LENGTH = 7 };

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

static kit_helper last;
static uint32_t client;
static uint32_t clients;
static uint64_t asked;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static void send_bytes(const unsigned char *bytes, uint32_t len) {
    const hostsim_unix_span span = {.ptr = bytes, .len = len};
    (void)hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, span);
}

static void send_raw(fuzz_bytes *bytes) {
    unsigned char raw[RAW_MOST];
    uint32_t len = next_byte(bytes) % RAW_MOST;
    for (uint32_t index = 0; index < len; index++) raw[index] = next_byte(bytes);
    send_bytes(raw, len);
}

static void send_message(fuzz_bytes *bytes) {
    static unsigned char out[LINEWIRE_MOST];
    unsigned char text[RAW_MOST];
    linewire_message message = {.verb = LINEWIRE_SAY, .connection = 1, .number = next_byte(bytes) % 8u + 1u, .text = text};
    uint8_t form = next_byte(bytes);
    if (form % 4u == 0) message.verb = LINEWIRE_TAKEN;
    if (form % 4u == 1) {
        message.verb = LINEWIRE_GREETING;
        message.number--;
    }
    message.length = form % RAW_MOST;
    for (uint32_t index = 0; index < message.length; index++) {
        text[index] = linelink_kit_byte(KIT_FROM_HELPER, message.number, index);
    }
    send_bytes(out, linewire_write(out, &message));
}

static void connect_new(fuzz_bytes *bytes) {
    char greeting[] = "line 1 1 0\n";
    uint8_t form = next_byte(bytes);
    bool greets = form % 4u != 0;
    if (clients >= CLIENTS_MOST) return;
    clients++;
    if (form >= 128u) greeting[9] = "01234567"[form / 4u % 8u];
    client = linelink_raw(greeting, greets ? sizeof greeting - 1u : 0);
}

static void restart(void) {
    linelink_kit_crash();
    require(linelink_kit_start());
}

static void operate_net(fuzz_bytes *bytes, uint8_t what) {
    if (what < 2) connect_new(bytes);
    if (what >= 2 && what < 8) send_message(bytes);
    if (what == 8 || what == 9) send_raw(bytes);
    if (what == 10) (void)hostsim_unix_client_drain(&linelink_kit.net, client, next_byte(bytes));
    if (what == 11) (void)hostsim_unix_client_end(&linelink_kit.net, client, linelink_kit.clock.mono_ms);
}

static void operate(fuzz_bytes *bytes) {
    uint8_t what = next_byte(bytes) % 16u;
    operate_net(bytes, what);
    if (what == 12 && linelink_kit_ask(1, asked + 1u, ASKED_LENGTH)) asked++;
    if (what == 13) restart();
    if (what == 14) linelink_kit_link_only();
    if (what == 15) require(linelink_kit_host_only());
    require(linelink_kit_turns(what % 3u, what * 20u));
}

static void check_wire(const uint8_t *data, size_t size) {
    static unsigned char out[LINEWIRE_MOST];
    linewire_message message;
    uint32_t used = 0;
    uint32_t len = size > LINEWIRE_MOST ? (uint32_t)LINEWIRE_MOST : size & UINT32_MAX;
    if (len == 0 || linewire_read(data, len, &message, &used) != LINEWIRE_OK) return;
    require(used <= len && linewire_write(out, &message) == used);
    require(memcmp(out, data, used) == 0);
}

static void only_the_latest_stays(void) {
    for (uint32_t other = 1; other <= linelink_kit.net.client_count; other++) {
        if (other != client) (void)hostsim_unix_client_end(&linelink_kit.net, other, linelink_kit.clock.mono_ms);
    }
    require(linelink_kit_turns(QUIET_TURNS, LINELINK_POLL_MS));
}

static void check_a_good_helper_goes_on(void) {
    const kit_log *log = linelink_kit_log();
    uint64_t came;
    only_the_latest_stays();
    came = log->came[1];
    memset(&last, 0, sizeof last);
    last.connection = 1;
    last.got = log->taken[1];
    last.made = came + 1u;
    last.length = ASKED_LENGTH;
    for (uint32_t index = 0; index < SETTLE_TURNS && (log->came[1] != last.made || last.got != asked); index++) {
        linelink_helper_step(&last);
        require(linelink_kit_turns(2, LINELINK_POLL_MS));
    }
    require(log->came[1] == last.made && last.got == asked);
    require(last.faults == 0 && log->broken == 0);
    require(log->heard[1] <= log->taken[1]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    check_wire(data, size);
    linelink_kit_reset();
    client = 0;
    clients = 0;
    asked = 0;
    require(linelink_kit_start());
    for (uint32_t index = 0; index < OPERATIONS_MOST && bytes.position < bytes.size; index++) operate(&bytes);
    require(linelink_kit_log()->broken == 0);
    check_a_good_helper_goes_on();
    return 0;
}

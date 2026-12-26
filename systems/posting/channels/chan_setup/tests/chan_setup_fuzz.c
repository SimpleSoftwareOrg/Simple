#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static chan_setup_bench chan_setup_audit_fuzz_bench;
static bool chan_setup_audit_fuzz_ready;
static char chan_setup_audit_fuzz_raw[512];
static chan_setup_state chan_setup_audit_fuzz_owners;

static const char *const chan_setup_audit_fuzz_shapes[] = {
    "{}",
    "[]",
    "{",
    "{\"bogus\":1}",
    "{\"channel\":0}",
    "{\"channel\":17}",
    "{\"channel\":1}",
    "{\"channel\":2}",
    "{\"channel\":16}",
    "{\"channel\":\"1\"}",
    "{\"channel\":null}",
    "{\"channel\":1,\"channel\":2}",
    "{\"channel\":1,\"enabled\":false}",
    "{\"channel\":1,\"enabled\":true}",
    "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}",
    "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":false}",
    "{\"channel\":1,\"enabled\":\"true\",\"old_publisher_stopped\":true}",
    "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":\"yes\"}",
    "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"old_publisher_stopped\":false}",
    "{\"channel\":17,\"enabled\":false}",
    "{\"channel\":1,\"enabled\":false,\"extra\":1}",
    "{\"enabled\":false}",
    "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1}",
    "{\"first_delay_s\":59,\"repeat_s\":300,\"watch_days\":1}",
    "{\"first_delay_s\":86401,\"repeat_s\":300,\"watch_days\":1}",
    "{\"first_delay_s\":60,\"repeat_s\":299,\"watch_days\":1}",
    "{\"first_delay_s\":60,\"repeat_s\":604801,\"watch_days\":1}",
    "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":0}",
    "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":91}",
    "{\"first_delay_s\":\"60\",\"repeat_s\":300,\"watch_days\":1}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f100\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090A0B0C0D0E0F10\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f1g\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"00000000000000000000000000000000\",\"until_utc\":1800009999}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":0}",
    "{\"channel\":1,\"pub_id\":17,\"until_utc\":1}",
    "{\"first_delay_s\":60,\"repeat_s\":300}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\"}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":\"1\"}",
    "{\"first_delay_s\":60,\"first_delay_s\":61,\"repeat_s\":300,\"watch_days\":1}",
    "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}",
    "{\"channel\":0,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
    "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":-1}",
    "{\"channel\":1,\"enabled\":false,\"bogus\":true}"
};

static void chan_setup_audit_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void chan_setup_audit_fuzz_seen(evtest_rc stepped) {
    chan_setup_audit_fuzz_require(stepped != EVTEST_ARG);
}

static void chan_setup_audit_fuzz_fill_links(uint8_t selector) {
    uint32_t limit = (selector & 1u) != 0u ? 1023u : 1024u;
    uint32_t index;
    chan_watch_book *watch = chan_setup_bench_watch();
    for (index = 0u; index < limit; index++) {
        watch->links[index].used = 1u;
        memset(watch->links[index].pub_id, 0xAA, CHANNELS_ID_BYTES);
    }
}

static void chan_setup_audit_fuzz_seed_people(const uint8_t *data) {
    const char *owners[1] = {"owner@venue-example.test"};
    if ((data[0] & 1u) != 0u) {
        chan_setup_audit_fuzz_seen(chan_setup_bench_add_person(&chan_setup_audit_fuzz_bench, 1u, "Owner", owners[0]));
        if ((data[0] & 2u) != 0u) {
            chan_setup_audit_fuzz_seen(chan_setup_bench_seed_owners(&chan_setup_audit_fuzz_bench, owners, 1u, 100));
        }
    }
    if ((data[0] & 4u) != 0u) {
        chan_setup_audit_fuzz_seen(chan_setup_bench_add_person(&chan_setup_audit_fuzz_bench, 2u, "Staff", "staff@venue-example.test"));
    }
    if ((data[0] & 8u) != 0u) {
        chan_setup_audit_fuzz_seen(chan_setup_bench_add_person(&chan_setup_audit_fuzz_bench, 3u, "Guest", "guest@venue-example.test"));
    }
    if ((data[0] & 16u) != 0u) {
        chan_setup_bench_content()->roles[0] = (posting_roles_row){.person = 2u, .role = 1u, .used = 1u};
    }
    if ((data[0] & 32u) != 0u) {
        chan_setup_bench_content()->roles[1] = (posting_roles_row){.person = 3u, .role = 0u, .used = 1u};
    }
    if ((data[0] & 64u) != 0u) chan_setup_audit_fuzz_seen(chan_setup_bench_remove_person(&chan_setup_audit_fuzz_bench, 1u, 200));
    if ((data[0] & 128u) != 0u) chan_setup_audit_fuzz_seen(chan_setup_bench_remove_person(&chan_setup_audit_fuzz_bench, 2u, 200));
}

static void chan_setup_audit_fuzz_seed_channel(const uint8_t *data) {
    static const uint8_t modes[] = {1u, 2u, 3u};
    static const uint8_t services[] = {1u, 0u, 8u, 9u};
    posting_content_channel *slot;
    uint8_t mode_pick = (uint8_t)(data[10] % 3u);
    uint8_t service_pick = (uint8_t)((data[10] / 3u) % 4u);
    if ((data[9] & 1u) == 0u) return;
    chan_setup_bench_seed_ready_channel(1u, services[service_pick], (data[9] & 2u) != 0u,
                                        (data[9] & 4u) != 0u);
    slot = &chan_setup_bench_content()->channels[0];
    slot->mode = modes[mode_pick];
    slot->desc.mode = modes[mode_pick];
    if ((data[9] & 8u) != 0u) {
        slot->enabled = 0u;
        slot->desc.enabled = 0u;
    }
    if ((data[9] & 16u) != 0u) chan_setup_bench_content()->places.routes[0].enabled = 0u;
    if ((data[9] & 32u) != 0u) chan_setup_bench_content()->places.routes[0].used = 0u;
    if ((data[9] & 64u) != 0u) {
        chan_setup_bench_content()->places.route_slot_ids[0] = chan_setup_bench_place(1u);
    }
    if ((data[9] & 128u) != 0u) chan_setup_audit_fuzz_fill_links(data[11]);
}

static const char *chan_setup_audit_fuzz_raw_tail(const uint8_t *data, size_t size, uint32_t *len_out) {
    size_t copy = size > 16u ? size - 16u : 0u;
    size_t index;
    if (copy > sizeof chan_setup_audit_fuzz_raw - 1u) copy = sizeof chan_setup_audit_fuzz_raw - 1u;
    for (index = 0u; index < copy; index++) {
        uint8_t byte = data[16u + index];
        chan_setup_audit_fuzz_raw[index] = byte == 0u ? ' ' : (char)byte;
    }
    chan_setup_audit_fuzz_raw[copy] = '\0';
    *len_out = (uint32_t)copy;
    return chan_setup_audit_fuzz_raw;
}

static const char *chan_setup_audit_fuzz_args(const uint8_t *data, size_t size, uint32_t *len_out) {
    size_t count = sizeof chan_setup_audit_fuzz_shapes / sizeof chan_setup_audit_fuzz_shapes[0];
    size_t choice = data[8] % (count + 1u);
    if (choice < count) {
        *len_out = (uint32_t)strlen(chan_setup_audit_fuzz_shapes[choice]);
        return chan_setup_audit_fuzz_shapes[choice];
    }
    return chan_setup_audit_fuzz_raw_tail(data, size, len_out);
}

static void chan_setup_audit_fuzz_build(const uint8_t *data, uint32_t tail_len, call_request *req) {
    memset(req, 0, sizeof *req);
    req->ticket.conn = 1u + data[1];
    req->ticket.person = data[2] % 4u;
    req->ticket.tool = (uint16_t)(data[3] % 6u);
    req->ticket.caller = (uint8_t)(data[4] % 5u);
    req->ticket.reserved = data[5] & 1u;
    req->starts = 100u;
    req->address.system = (uint16_t)(data[6] % 18u);
    req->address.slot = (uint16_t)(data[7] % 6u);
    req->args_bytes = tail_len;
    if ((data[11] & 2u) != 0u && tail_len < CALL_ARGS_MAX) req->args_bytes = tail_len + 1u;
    if ((data[11] & 4u) != 0u) req->args_bytes = CALL_ARGS_MAX + 1u;
    if ((data[11] & 8u) != 0u) req->ticket.tool = 160u;
}

static void chan_setup_audit_fuzz_fold(const uint8_t *data, size_t size) {
    static const uint16_t kinds[] = {
        POSTING_FOREIGN_PEOPLE_ADDED, POSTING_FOREIGN_PEOPLE_EMAIL_SET,
        POSTING_FOREIGN_PEOPLE_REMOVED, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED,
        CHANNELS_SETUP_AUDITED, 12345u
    };
    ev_head head = {0};
    uint32_t len = size > 512u ? 512u : (uint32_t)size;
    memset(&chan_setup_audit_fuzz_owners, 0, sizeof chan_setup_audit_fuzz_owners);
    head.kind = kinds[data[12] % (sizeof kinds / sizeof kinds[0])];
    head.len = len;
    head.time_us = (int64_t)data[13] * 1000;
    (void)chan_setup_fold(&chan_setup_audit_fuzz_owners, &head, data);
    chan_setup_audit_fuzz_require(chan_setup_owner_count(&chan_setup_audit_fuzz_owners) <= 4u);
    chan_setup_audit_fuzz_require(chan_setup_audit_total(&chan_setup_audit_fuzz_owners) <= 64u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    call_request req;
    const char *args;
    uint32_t args_len = 0u;
    if (!chan_setup_audit_fuzz_ready) {
        chan_setup_audit_fuzz_require(chan_setup_bench_open(&chan_setup_audit_fuzz_bench));
        chan_setup_audit_fuzz_ready = true;
    }
    if (size < 16u) return 0;
    chan_setup_audit_fuzz_fold(data, size);
    chan_setup_bench_reset(&chan_setup_audit_fuzz_bench);
    chan_setup_audit_fuzz_seed_people(data);
    chan_setup_audit_fuzz_seed_channel(data);
    args = chan_setup_audit_fuzz_args(data, size, &args_len);
    chan_setup_audit_fuzz_build(data, args_len, &req);
    chan_setup_audit_fuzz_require(chan_setup_bench_ask_raw(&chan_setup_audit_fuzz_bench, &req, (const unsigned char *)args,
                                                           args_len) != EVTEST_ARG);
    chan_setup_audit_fuzz_require(chan_setup_bench_records_valid(&chan_setup_audit_fuzz_bench));
    chan_setup_audit_fuzz_require(chan_setup_bench_count(&chan_setup_audit_fuzz_bench, CHANNELS_SETUP_AUDITED) <= 1u);
    chan_setup_audit_fuzz_require(chan_setup_bench_count(&chan_setup_audit_fuzz_bench, CHANNELS_CALL_REPLY) <= 1u);
    return 0;
}

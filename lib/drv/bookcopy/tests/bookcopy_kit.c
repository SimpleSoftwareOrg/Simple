#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum { BOOKCOPY_KIT_GOOD_MS = 5, BOOKCOPY_KIT_FILE_MODE = 0600, BOOKCOPY_KIT_HALF_STEPS = 100 };

static const char bookcopy_kit_name[] = "keybook";

void bookcopy_kit_fill(unsigned char *bytes, uint32_t size, uint8_t seed) {
    for (uint32_t index = 0; index < size; index++) {
        bytes[index] = testfit_low_u8(((index * 31u) >> 8u) + seed + index);
    }
}

bool bookcopy_kit_same_bytes(const unsigned char *bytes, uint32_t size, uint8_t seed) {
    for (uint32_t index = 0; index < size; index++) {
        unsigned char want = testfit_low_u8(((index * 31u) >> 8u) + seed + index);
        if (bytes[index] != want) return false;
    }
    return true;
}

bool bookcopy_kit_make(bookcopy_book *book, unsigned char *bytes, uint32_t size, uint8_t seed) {
    memset(book, 0, sizeof *book);
    bookcopy_kit_fill(bytes, size, seed);
    book->bytes = size;
    return sha256_of(bytes, size, book->digest);
}

static void count_wire(bookcopy_kit *kit, uint16_t from_host, uint16_t into_host, const unsigned char *frame) {
    bookcopy_book seen = {0};
    uint16_t kind = bookcopy_wire_read(frame, BOOKCOPY_WIRE_BYTES, &seen);
    if (kind == BOOKCOPY_OFFER) kit->offers_sent++;
    if (kind == BOOKCOPY_HAVE) {
        kit->haves_sent++;
        if (from_host < BOOKCOPY_KIT_HOSTS) {
            kit->have_count[from_host]++;
            kit->last_have[from_host] = seen.number;
        }
    }
    (void)into_host;
}

static void count_listframe(bookcopy_kit *kit, uint16_t into_host, const unsigned char *frame, uint32_t length) {
    if (listframe_read(frame, length, &kit->frame_work) != LISTFRAME_OK) return;
    if (kit->frame_work.kind == LISTFRAME_ASK) {
        kit->asks_sent++;
        return;
    }
    if (kit->frame_work.kind != LISTFRAME_PART) return;
    kit->parts_sent++;
    for (uint32_t index = 0; index < kit->watch_count; index++) {
        if (memcmp(kit->watches[index].digest, kit->frame_work.body.part.digest, BOOKCOPY_DIGEST_BYTES) == 0 &&
            into_host < BOOKCOPY_KIT_HOSTS) {
            kit->watches[index].parts_to[into_host]++;
        }
    }
}

static bool kit_send(void *context, uint16_t target_machine, const unsigned char *frame, uint32_t length) {
    bookcopy_kit_slot *slot = context;
    bookcopy_kit *kit = slot->kit;
    uint16_t into_host;
    if (target_machine < 1u || target_machine > BOOKCOPY_KIT_HOSTS || length > NETSIM_FRAME_BYTES) return false;
    into_host = target_machine - 1u;
    kit->frames_sent++;
    if (length == BOOKCOPY_WIRE_BYTES) {
        count_wire(kit, slot->host, into_host, frame);
    } else {
        count_listframe(kit, into_host, frame, length);
    }
    kit->wire.path = (netsim_path){slot->host, into_host};
    kit->wire.len = length;
    memcpy(kit->wire.bytes, frame, length);
    return netsim_send(&kit->net, &kit->wire, kit->now_ms) == NETSIM_OK;
}

static uint32_t kit_take(void *context, uint16_t *machine, unsigned char frame[LISTFRAME_MOST_BYTES]) {
    bookcopy_kit_slot *slot = context;
    uint32_t length;
    if (!slot->has_frame) return 0;
    *machine = slot->from_machine;
    length = slot->frame_len;
    memcpy(frame, slot->frame, length);
    slot->has_frame = false;
    slot->frame_len = 0;
    return length;
}

static bool kit_copied(void *context, const keyring_book_copied *event) {
    bookcopy_kit *kit = context;
    if (kit->event_count < BOOKCOPY_KIT_EVENTS) kit->events[kit->event_count] = *event;
    kit->event_count++;
    return true;
}

static const bookcopy_line_ops kit_line_ops = {.send = kit_send, .take = kit_take};
static const bookcopy_told_ops kit_told_ops = {.copied = kit_copied};

static bookcopy_config sender_config(bookcopy_kit *kit) {
    bookcopy_config config = {
        .files = simfs_port(&kit->disks[0]),
        .name = core_str_from_cstr(bookcopy_kit_name),
        .line = {&kit->slots[0], &kit_line_ops},
        .machine_count = kit->receiver_count,
    };
    for (uint16_t index = 0; index < kit->receiver_count; index++) {
        config.machines[index] = testfit_u16(index + BOOKCOPY_KIT_FIRST_RECEIVER);
    }
    return config;
}

static bookcopy_config receiver_config(bookcopy_kit *kit, uint32_t index) {
    return (bookcopy_config){
        .files = simfs_port(&kit->disks[index + 1u]),
        .name = core_str_from_cstr(bookcopy_kit_name),
        .line = {&kit->slots[index + 1u], &kit_line_ops},
        .machines = {BOOKCOPY_KIT_SENDER},
        .machine_count = 1u,
    };
}

bool bookcopy_kit_open_sender(bookcopy_kit *kit) {
    bookcopy_config config = sender_config(kit);
    bookcopy_told told = {kit, &kit_told_ops};
    return bookcopy_sender_init(&kit->sender, &config, &told);
}

bool bookcopy_kit_open_receiver(bookcopy_kit *kit, uint32_t index) {
    bookcopy_config config;
    if (index >= kit->receiver_count) return false;
    config = receiver_config(kit, index);
    return bookcopy_receiver_open(&kit->receivers[index], &config);
}

static bool init_disks(bookcopy_kit *kit) {
    for (uint16_t host = 0; host < BOOKCOPY_KIT_HOSTS; host++) {
        kit->slots[host].kit = kit;
        kit->slots[host].host = host;
        kit->slots[host].machine = (host + 1u) & UINT16_MAX;
        if (!simfs_init(&kit->disks[host], (simfs_storage){kit->storage[host], BOOKCOPY_KIT_DISK_ROOM}, BOOKCOPY_KIT_DISK_FILES, BOOKCOPY_KIT_DISK_LIMIT)) {
            return false;
        }
    }
    return true;
}

bool bookcopy_kit_init(bookcopy_kit *kit, uint32_t receiver_count, uint64_t seed) {
    simrng_t random;
    if (receiver_count == 0u || receiver_count > BOOKCOPY_KIT_MOST_RECEIVERS) return false;
    memset(kit, 0, sizeof *kit);
    kit->receiver_count = receiver_count;
    simrng_seed(&random, seed);
    if (!netsim_init(&kit->net, BOOKCOPY_KIT_HOSTS, &random) || !init_disks(kit)) return false;
    if (!bookcopy_kit_good_net(kit) || !bookcopy_kit_open_sender(kit)) return false;
    for (uint32_t index = 0; index < receiver_count; index++) {
        if (!bookcopy_kit_open_receiver(kit, index)) return false;
    }
    return true;
}

bool bookcopy_kit_set_link(bookcopy_kit *kit, uint16_t from_host, uint16_t into_host, const netsim_link *link) {
    return netsim_link_set(&kit->net, (netsim_path){from_host, into_host}, link, kit->now_ms);
}

bool bookcopy_kit_good_net(bookcopy_kit *kit) {
    netsim_link link = {.least_ms = BOOKCOPY_KIT_GOOD_MS, .most_ms = BOOKCOPY_KIT_GOOD_MS, .ordered = true};
    for (uint16_t from_host = 0; from_host < BOOKCOPY_KIT_HOSTS; from_host++) {
        for (uint16_t into_host = 0; into_host < BOOKCOPY_KIT_HOSTS; into_host++) {
            if (from_host == into_host) continue;
            if (!bookcopy_kit_set_link(kit, from_host, into_host, &link)) return false;
        }
    }
    return true;
}

bool bookcopy_kit_cut_both(bookcopy_kit *kit, uint32_t receiver_index, bool cut) {
    netsim_link link = {.least_ms = BOOKCOPY_KIT_GOOD_MS, .most_ms = BOOKCOPY_KIT_GOOD_MS, .ordered = true, .cut = cut};
    uint16_t host = testfit_u16(receiver_index + 1u);
    return bookcopy_kit_set_link(kit, 0, host, &link) && bookcopy_kit_set_link(kit, host, 0, &link);
}

bool bookcopy_kit_write_book(bookcopy_kit *kit, uint32_t host, const unsigned char *bytes, uint32_t size) {
    ports_kfs_t files = simfs_port(&kit->disks[host]);
    return files.ops->replace(files.ctx, core_str_from_cstr(bookcopy_kit_name), (ports_bytes_t){bytes, size}, BOOKCOPY_KIT_FILE_MODE) ==
           PORTS_KFS_OK;
}

bool bookcopy_kit_offer(bookcopy_kit *kit, uint32_t size, uint8_t seed, uint64_t number) {
    bookcopy_book book;
    if (!bookcopy_kit_make(&book, kit->scratch, size, seed)) return false;
    book.number = number;
    if (!bookcopy_kit_write_book(kit, 0, kit->scratch, size)) return false;
    return bookcopy_sender_offer(&kit->sender, &book) == BOOKCOPY_OFFERED;
}

static void update_dead(bookcopy_kit *kit, uint16_t host) {
    uint64_t room = 0;
    if (simfs_free_bytes(&kit->disks[host], &room) == PORTS_KFS_E_IO) kit->slots[host].dead = true;
}

static void turn_host(bookcopy_kit *kit, uint16_t host) {
    if (kit->slots[host].dead) return;
    if (host == 0u) {
        bookcopy_sender_turn(&kit->sender, kit->now_ms);
    } else {
        bookcopy_receiver_turn(&kit->receivers[host - 1u], kit->now_ms);
    }
    update_dead(kit, host);
}

void bookcopy_kit_step(bookcopy_kit *kit) {
    while (netsim_take(&kit->net, kit->now_ms, &kit->wire)) {
        uint16_t into = kit->wire.path.into;
        bookcopy_kit_slot *slot;
        if (into >= 1u + kit->receiver_count) continue;
        slot = &kit->slots[into];
        if (slot->dead) continue;
        slot->from_machine = kit->wire.path.from + 1u;
        slot->frame_len = kit->wire.len;
        memcpy(slot->frame, kit->wire.bytes, kit->wire.len);
        slot->has_frame = true;
        turn_host(kit, into);
    }
    for (uint16_t host = 0; host < 1u + kit->receiver_count; host++) {
        turn_host(kit, host);
    }
    kit->now_ms++;
}

bool bookcopy_kit_half(bookcopy_kit *kit, uint32_t receiver_index) {
    bookcopy_receiver *receiver = &kit->receivers[receiver_index];
    for (uint32_t step = 0; step < BOOKCOPY_KIT_HALF_STEPS; step++) {
        bookcopy_kit_step(kit);
        if (receiver->collects && receiver->missing == 2u) return true;
    }
    return false;
}

bool bookcopy_kit_revive(bookcopy_kit *kit, uint32_t receiver_index) {
    uint16_t host = testfit_u16(receiver_index + 1u);
    if (!simfs_revive(&kit->disks[host])) return false;
    kit->slots[host].dead = false;
    kit->slots[host].has_frame = false;
    kit->slots[host].frame_len = 0;
    return bookcopy_kit_open_receiver(kit, receiver_index);
}

ports_kfs_err_t bookcopy_kit_read(bookcopy_kit *kit, uint32_t host, const char *name, size_t *count) {
    ports_kfs_t files = simfs_port(&kit->disks[host]);
    return files.ops->read_all(files.ctx, core_str_from_cstr(name), (ports_room_t){kit->check_buf, sizeof kit->check_buf}, count);
}

void bookcopy_kit_watch_digest(bookcopy_kit *kit, const uint8_t digest[BOOKCOPY_DIGEST_BYTES]) {
    if (kit->watch_count >= BOOKCOPY_KIT_WATCHES) return;
    memcpy(kit->watches[kit->watch_count].digest, digest, BOOKCOPY_DIGEST_BYTES);
    kit->watches[kit->watch_count].used = true;
    kit->watch_count++;
}

uint64_t bookcopy_kit_watched_parts(const bookcopy_kit *kit, uint32_t watch_index, uint16_t host) {
    if (watch_index >= kit->watch_count || host >= BOOKCOPY_KIT_HOSTS) return 0;
    return kit->watches[watch_index].parts_to[host];
}

void bookcopy_kit_reset_counts(bookcopy_kit *kit) {
    kit->frames_sent = 0;
    kit->offers_sent = 0;
    kit->asks_sent = 0;
    kit->parts_sent = 0;
    kit->haves_sent = 0;
    kit->event_count = 0;
    memset(kit->have_count, 0, sizeof kit->have_count);
    memset(kit->last_have, 0, sizeof kit->last_have);
}

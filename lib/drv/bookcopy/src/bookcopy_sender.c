#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"

bool bookcopy_sender_init(bookcopy_sender *sender, const bookcopy_config *config, const bookcopy_told *told) {
    if (sender == NULL) return false;
    memset(sender, 0, sizeof *sender);
    if (!bookcopy_config_sound(config) || told == NULL || told->ops == NULL || told->ops->copied == NULL) return false;
    sender->config = *config;
    sender->told = *told;
    sender->ready = true;
    return true;
}

bookcopy_rc bookcopy_sender_offer(bookcopy_sender *sender, const bookcopy_book *book) {
    ports_kfs_t files;
    size_t count = 0;
    if (sender == NULL || !sender->ready || !bookcopy_book_sound(book)) return BOOKCOPY_BAD_BOOK;
    if (sender->book.number > 0u && book->number < sender->book.number) return BOOKCOPY_OLD_NUMBER;
    sender->active = false;
    files = sender->config.files;
    if (files.ops->read_all(files.ctx, sender->config.name, (ports_room_t){sender->bytes, sizeof sender->bytes}, &count) != PORTS_KFS_OK) {
        return BOOKCOPY_NOT_READ;
    }
    if (count != book->bytes || !bookcopy_digest_matches(sender->bytes, book->bytes, book->digest)) {
        return BOOKCOPY_OTHER_FILE;
    }
    sender->book = *book;
    memset(sender->peers, 0, sizeof sender->peers);
    sender->active = true;
    return BOOKCOPY_OFFERED;
}

static void send_one_part(bookcopy_sender *sender, uint16_t machine, uint64_t begin, uint32_t count) {
    listframe *part = &sender->frames.write;
    uint32_t length = 0;
    memset(part, 0, sizeof *part);
    part->kind = LISTFRAME_PART;
    part->count = count;
    part->bytes = sender->bytes + begin;
    memcpy(part->body.part.digest, sender->book.digest, BOOKCOPY_DIGEST_BYTES);
    part->body.part.whole = sender->book.bytes;
    part->body.part.begin = begin;
    if (listframe_write(sender->frames.goes, &length, part) == LISTFRAME_OK) {
        (void)sender->config.line.ops->send(sender->config.line.context, machine, sender->frames.goes, length);
    }
}

static void send_parts(bookcopy_sender *sender, uint16_t machine, uint64_t begin) {
    if (begin >= sender->book.bytes || begin % LISTFRAME_PIECE_BYTES != 0u) return;
    for (uint32_t slot = 0; slot < BOOKCOPY_WINDOW && begin < sender->book.bytes; slot++) {
        uint64_t left = sender->book.bytes - begin;
        uint32_t count = left < LISTFRAME_PIECE_BYTES ? left & UINT32_MAX : LISTFRAME_PIECE_BYTES;
        send_one_part(sender, machine, begin, count);
        begin += count;
    }
}

static void handle_sender_frame(bookcopy_sender *sender, uint16_t machine, uint32_t length) {
    uint32_t peer = bookcopy_peer_of(&sender->config, machine);
    bookcopy_book seen = {0};
    if (peer >= sender->config.machine_count) return;
    if (bookcopy_wire_read(sender->frames.came, length, &seen) == BOOKCOPY_HAVE) {
        if (bookcopy_same_book(&seen, &sender->book) && sender->peers[peer].there == BOOKCOPY_WAITS) {
            sender->peers[peer].there = BOOKCOPY_HAS;
        }
        return;
    }
    if (listframe_read(sender->frames.came, length, &sender->frames.read) != LISTFRAME_OK) return;
    if (sender->frames.read.kind != LISTFRAME_ASK) return;
    if (memcmp(sender->frames.read.body.ask.digest, sender->book.digest, BOOKCOPY_DIGEST_BYTES) != 0) return;
    send_parts(sender, machine, sender->frames.read.body.ask.begin);
}

static void offer_peers(bookcopy_sender *sender, uint64_t now_ms) {
    for (uint32_t peer = 0; peer < sender->config.machine_count; peer++) {
        bookcopy_peer *state = &sender->peers[peer];
        if (state->there != BOOKCOPY_WAITS) continue;
        if (state->offered && now_ms - state->offered_ms < BOOKCOPY_OFFER_MS) continue;
        if (bookcopy_wire_write(sender->frames.goes, BOOKCOPY_OFFER, &sender->book) == BOOKCOPY_WIRE_BYTES) {
            (void)sender->config.line.ops->send(sender->config.line.context, sender->config.machines[peer], sender->frames.goes,
                                           BOOKCOPY_WIRE_BYTES);
        }
        state->offered = true;
        state->offered_ms = now_ms;
    }
}

static void tell_copied(bookcopy_sender *sender) {
    for (uint32_t peer = 0; peer < sender->config.machine_count; peer++) {
        keyring_book_copied event = {0};
        if (sender->peers[peer].there != BOOKCOPY_HAS) continue;
        memcpy(event.digest, sender->book.digest, BOOKCOPY_DIGEST_BYTES);
        event.number = sender->book.number;
        event.machine = sender->config.machines[peer];
        if (sender->told.ops->copied(sender->told.context, &event)) sender->peers[peer].there = BOOKCOPY_TOLD;
    }
}

void bookcopy_sender_turn(bookcopy_sender *sender, uint64_t now_ms) {
    if (sender == NULL || !sender->active) return;
    for (uint32_t taken = 0; taken < BOOKCOPY_TAKES; taken++) {
        uint16_t machine = 0;
        uint32_t length = sender->config.line.ops->take(sender->config.line.context, &machine, sender->frames.came);
        if (length == 0u) break;
        handle_sender_frame(sender, machine, length);
    }
    offer_peers(sender, now_ms);
    tell_copied(sender);
}

uint32_t bookcopy_sender_waiting(const bookcopy_sender *sender) {
    uint32_t waiting = 0;
    if (sender == NULL || !sender->ready) return 0;
    if (!sender->active) return sender->config.machine_count;
    for (uint32_t peer = 0; peer < sender->config.machine_count; peer++) {
        if (sender->peers[peer].there == BOOKCOPY_WAITS) waiting++;
    }
    return waiting;
}

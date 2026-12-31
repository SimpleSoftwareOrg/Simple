#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"

static uint32_t piece_count(uint32_t bytes) {
    return (bytes + LISTFRAME_PIECE_BYTES - 1u) / LISTFRAME_PIECE_BYTES;
}

static bool is_marked(const bookcopy_receiver *receiver, size_t piece) {
    return (receiver->marks[piece / BOOKCOPY_PIECES_OF_WORD] & (UINT64_C(1) << (piece % BOOKCOPY_PIECES_OF_WORD))) != 0u;
}

static void mark_piece(bookcopy_receiver *receiver, size_t piece) {
    receiver->marks[piece / BOOKCOPY_PIECES_OF_WORD] |= UINT64_C(1) << (piece % BOOKCOPY_PIECES_OF_WORD);
}

static uint32_t first_missing(const bookcopy_receiver *receiver) {
    uint32_t total = piece_count(receiver->coming.bytes);
    for (uint32_t piece = 0; piece < total; piece++) {
        if (!is_marked(receiver, piece)) return piece;
    }
    return total;
}

static void send_ask(bookcopy_receiver *receiver, uint64_t now_ms) {
    uint32_t first = first_missing(receiver);
    uint32_t length = 0;
    listframe *ask = &receiver->frames.write;
    memset(ask, 0, sizeof *ask);
    ask->kind = LISTFRAME_ASK;
    memcpy(ask->body.ask.digest, receiver->coming.digest, BOOKCOPY_DIGEST_BYTES);
    ask->body.ask.begin = (uint64_t)first * LISTFRAME_PIECE_BYTES;
    if (listframe_write(receiver->frames.goes, &length, ask) == LISTFRAME_OK) {
        (void)receiver->config.line.ops->send(receiver->config.line.context, receiver->source, receiver->frames.goes, length);
    }
    receiver->asked_to = first + BOOKCOPY_WINDOW;
    receiver->asked_ms = now_ms;
}

static void send_have(bookcopy_receiver *receiver, uint16_t machine, const bookcopy_book *book) {
    if (bookcopy_wire_write(receiver->frames.goes, BOOKCOPY_HAVE, book) == BOOKCOPY_WIRE_BYTES) {
        (void)receiver->config.line.ops->send(receiver->config.line.context, machine, receiver->frames.goes,
                                         BOOKCOPY_WIRE_BYTES);
    }
}

static void start_collecting(bookcopy_receiver *receiver, uint16_t machine, const bookcopy_book *offered, uint64_t now_ms) {
    receiver->coming = *offered;
    memset(receiver->marks, 0, sizeof receiver->marks);
    receiver->missing = piece_count(offered->bytes);
    receiver->source = machine;
    receiver->collects = true;
    receiver->news_ms = now_ms;
    send_ask(receiver, now_ms);
}

static void handle_offer(bookcopy_receiver *receiver, uint16_t machine, const bookcopy_book *offered, uint64_t now_ms) {
    if (offered->number <= receiver->held.number) {
        send_have(receiver, machine, &receiver->held);
        return;
    }
    if (receiver->collects && offered->number < receiver->coming.number) return;
    if (receiver->collects && offered->number == receiver->coming.number) {
        if (bookcopy_same_book(offered, &receiver->coming)) receiver->source = machine;
        return;
    }
    start_collecting(receiver, machine, offered, now_ms);
}

static bool part_fits(const bookcopy_receiver *receiver, const listframe *frame) {
    const listframe_part *part = &frame->body.part;
    uint64_t left;
    uint64_t want;
    if (!receiver->collects || frame->kind != LISTFRAME_PART) return false;
    if (memcmp(part->digest, receiver->coming.digest, BOOKCOPY_DIGEST_BYTES) != 0) return false;
    if (part->whole != receiver->coming.bytes || part->begin >= part->whole) return false;
    if (part->begin % LISTFRAME_PIECE_BYTES != 0u) return false;
    left = part->whole - part->begin;
    want = left < LISTFRAME_PIECE_BYTES ? left : LISTFRAME_PIECE_BYTES;
    return frame->count == want;
}

static void finish_book(bookcopy_receiver *receiver, uint16_t machine) {
    receiver->collects = false;
    if (!bookcopy_digest_matches(receiver->bytes, receiver->coming.bytes, receiver->coming.digest)) return;
    if (bookcopy_store(receiver)) send_have(receiver, machine, &receiver->coming);
}

static void handle_part(bookcopy_receiver *receiver, uint16_t machine, const listframe *frame, uint64_t now_ms) {
    size_t begin;
    size_t piece;
    if (!part_fits(receiver, frame)) return;
    begin = frame->body.part.begin;
    piece = begin / LISTFRAME_PIECE_BYTES;
    if (is_marked(receiver, piece)) return;
    memcpy(receiver->bytes + begin, frame->bytes, frame->count);
    mark_piece(receiver, piece);
    receiver->missing--;
    receiver->news_ms = now_ms;
    if (receiver->missing == 0u) {
        finish_book(receiver, machine);
        return;
    }
    if (first_missing(receiver) >= receiver->asked_to) send_ask(receiver, now_ms);
}

static void handle_receiver_frame(bookcopy_receiver *receiver, uint16_t machine, uint32_t length, uint64_t now_ms) {
    bookcopy_book offered = {0};
    if (bookcopy_peer_of(&receiver->config, machine) >= receiver->config.machine_count) return;
    if (bookcopy_wire_read(receiver->frames.came, length, &offered) == BOOKCOPY_OFFER) {
        handle_offer(receiver, machine, &offered, now_ms);
        return;
    }
    if (listframe_read(receiver->frames.came, length, &receiver->frames.read) != LISTFRAME_OK) return;
    handle_part(receiver, machine, &receiver->frames.read, now_ms);
}

static void ask_or_give_up(bookcopy_receiver *receiver, uint64_t now_ms) {
    if (!receiver->collects) return;
    if (now_ms - receiver->news_ms >= BOOKCOPY_QUIET_MS) {
        receiver->collects = false;
        return;
    }
    if (now_ms - receiver->asked_ms >= BOOKCOPY_ASK_MS) send_ask(receiver, now_ms);
}

void bookcopy_receiver_turn(bookcopy_receiver *receiver, uint64_t now_ms) {
    if (receiver == NULL || !receiver->ready) return;
    for (uint32_t taken = 0; taken < BOOKCOPY_TAKES; taken++) {
        uint16_t machine = 0;
        uint32_t length = receiver->config.line.ops->take(receiver->config.line.context, &machine, receiver->frames.came);
        if (length == 0u) break;
        handle_receiver_frame(receiver, machine, length, now_ms);
    }
    ask_or_give_up(receiver, now_ms);
}

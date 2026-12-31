#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, FUZZ_BOOKS = 4, DISK_ROOM = 1048576 };

static const uint32_t book_sizes[FUZZ_BOOKS] = {1, 3968, 5000, 63489};

static simfs_t disk;
static _Alignas(16) unsigned char storage[DISK_ROOM];
static bookcopy_receiver receiver;
static bookcopy_book books[FUZZ_BOOKS];
static unsigned char contents[FUZZ_BOOKS][63489];
static unsigned char check_buf[63489];
static unsigned char round_trip[BOOKCOPY_WIRE_BYTES];
static unsigned char in_frame[LISTFRAME_MOST_BYTES];
static listframe list_work;
static bool has_frame;
static uint32_t in_len;
static uint64_t now_ms;
static uint64_t newest;
static bool saw_have;
static bookcopy_book last_have;

static void require(bool holds) {
    if (!holds) abort();
}

static void init_books(void) {
    for (uint32_t index = 0; index < FUZZ_BOOKS; index++) {
        uint8_t seed = (index + 1u) & UINT8_MAX;
        require(bookcopy_kit_make(&books[index], contents[index], book_sizes[index], seed));
        books[index].number = seed;
    }
}

static bool fuzz_send(void *context, uint16_t machine, const unsigned char *frame, uint32_t length) {
    bookcopy_book seen = {0};
    (void)context;
    (void)machine;
    if (bookcopy_wire_read(frame, length, &seen) == BOOKCOPY_HAVE) {
        saw_have = true;
        last_have = seen;
        if (seen.number > newest) newest = seen.number;
    }
    return true;
}

static uint32_t fuzz_take(void *context, uint16_t *machine, unsigned char frame[LISTFRAME_MOST_BYTES]) {
    uint32_t length = in_len;
    (void)context;
    if (!has_frame) return 0;
    *machine = 2;
    memcpy(frame, in_frame, length);
    has_frame = false;
    in_len = 0;
    return length;
}

static const bookcopy_line_ops fuzz_line_ops = {.send = fuzz_send, .take = fuzz_take};

static bool open_receiver(void) {
    bookcopy_config config = {
        .files = simfs_port(&disk),
        .name = core_str_from_cstr("keybook"),
        .line = {NULL, &fuzz_line_ops},
        .machines = {2},
        .machine_count = 1u,
    };
    return bookcopy_receiver_open(&receiver, &config);
}

static bool disk_dead(void) {
    uint64_t room = 0;
    return simfs_free_bytes(&disk, &room) == PORTS_KFS_E_IO;
}

static void deliver_frame(uint32_t length) {
    in_len = length;
    has_frame = true;
    saw_have = false;
    bookcopy_receiver_turn(&receiver, now_ms);
}

static void op_offer(uint8_t index_byte) {
    uint32_t index = index_byte % FUZZ_BOOKS;
    uint32_t length = bookcopy_wire_write(in_frame, BOOKCOPY_OFFER, &books[index]);
    require(length == BOOKCOPY_WIRE_BYTES);
    deliver_frame(length);
}

static void op_part(const uint8_t *code, bool corrupt) {
    uint32_t index = code[1] % FUZZ_BOOKS;
    uint32_t total = (book_sizes[index] + LISTFRAME_PIECE_BYTES - 1u) / LISTFRAME_PIECE_BYTES;
    uint64_t begin = code[2] == UINT8_MAX ? (uint64_t)1u << 32u : (uint64_t)(code[2] % total) * LISTFRAME_PIECE_BYTES;
    uint64_t left = begin < book_sizes[index] ? book_sizes[index] - begin : 1u;
    uint32_t count = left > LISTFRAME_PIECE_BYTES ? LISTFRAME_PIECE_BYTES : left & UINT32_MAX;
    uint32_t length = 0;
    memcpy(check_buf, contents[index] + (begin < book_sizes[index] ? begin : 0u), count);
    if (corrupt && count > 0u) check_buf[code[3] % count] ^= 1u;
    memset(&list_work, 0, sizeof list_work);
    list_work.kind = LISTFRAME_PART;
    list_work.count = count;
    list_work.bytes = check_buf;
    memcpy(list_work.body.part.digest, books[index].digest, BOOKCOPY_DIGEST_BYTES);
    list_work.body.part.whole = book_sizes[index];
    list_work.body.part.begin = begin;
    if (listframe_write(in_frame, &length, &list_work) == LISTFRAME_OK) deliver_frame(length);
}

static void check_disk(void) {
    size_t count = 0;
    ports_kfs_t files = simfs_port(&disk);
    ports_kfs_err_t said = files.ops->read_all(files.ctx, core_str_from_cstr("keybook"), (ports_room_t){check_buf, sizeof check_buf}, &count);
    uint64_t found_number = 0;
    if (said == PORTS_KFS_OK) {
        for (uint32_t index = 0; index < FUZZ_BOOKS; index++) {
            if (count == book_sizes[index] && memcmp(check_buf, contents[index], count) == 0) {
                found_number = books[index].number;
            }
        }
        require(found_number != 0u);
    } else {
        require(said == PORTS_KFS_E_NOT_FOUND);
    }
    require(files.ops->read_all(files.ctx, core_str_from_cstr("keybook.next"), (ports_room_t){check_buf, sizeof check_buf}, &count) ==
            PORTS_KFS_E_NOT_FOUND);
    require(found_number == receiver.held.number);
    require(found_number >= newest);
    if (saw_have) require(last_have.number == found_number);
}

static void run_op(const uint8_t *code) {
    uint8_t kind = code[0] % 6u;
    if (kind == 0u) op_offer(code[1]);
    if (kind == 1u) op_part(code, false);
    if (kind == 2u) op_part(code, true);
    if (kind == 3u) {
        now_ms += code[1];
        saw_have = false;
        bookcopy_receiver_turn(&receiver, now_ms);
    }
    if (kind == 4u) (void)simfs_fault(&disk, &(simfs_fault_t){SIMFS_FAULT_DIE, code[1] % 18u + 1u});
    if (kind == 5u) {
        require(simfs_revive(&disk) && open_receiver());
        saw_have = false;
    }
}

static void check_wire_fuzz(const uint8_t *data, size_t size) {
    bookcopy_book book = {0};
    uint16_t kind;
    if (size != BOOKCOPY_WIRE_BYTES) return;
    kind = bookcopy_wire_read(data, BOOKCOPY_WIRE_BYTES, &book);
    if (kind == 0u) return;
    require(bookcopy_wire_write(round_trip, kind, &book) == BOOKCOPY_WIRE_BYTES);
    require(memcmp(round_trip, data, BOOKCOPY_WIRE_BYTES) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_wire_fuzz(data, size);
    init_books();
    now_ms = 0;
    newest = 0;
    saw_have = false;
    has_frame = false;
    in_len = 0;
    require(simfs_init(&disk, (simfs_storage){storage, sizeof storage}, 8, 512000));
    require(open_receiver());
    for (size_t offset = 0; offset + OP_BYTES <= size && offset < OPS_MOST * OP_BYTES; offset += OP_BYTES) {
        run_op(data + offset);
        if (disk_dead()) {
            require(simfs_revive(&disk) && open_receiver());
            saw_have = false;
        }
        check_disk();
    }
    return 0;
}

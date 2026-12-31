#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"

enum { SMALL_BYTES = 5000, MEDIUM_BYTES = 69848, DISK_ROOM = 200000, QUEUE_MOST = 32 };

typedef struct fake_line {
    uint32_t sent_count;
    uint32_t sent_offers;
    uint32_t sent_parts;
    uint32_t sent_part_lens[QUEUE_MOST];
    uint16_t sent_machine;
    uint32_t event_count;
    uint32_t copied_calls;
    uint32_t refuse_copied;
    keyring_book_copied last_event;
    bool flood;
    uint32_t take_calls;
    uint32_t queued;
    uint32_t queue_pos;
    uint16_t queue_from[QUEUE_MOST];
    uint32_t queue_len[QUEUE_MOST];
    unsigned char queue_bytes[QUEUE_MOST][LISTFRAME_MOST_BYTES];
} fake_line;

static fake_line line;
static simfs_t disk;
static _Alignas(16) unsigned char storage[DISK_ROOM];
static bookcopy_sender sender;
static bookcopy_receiver receiver;
static unsigned char book_bytes[MEDIUM_BYTES];
static unsigned char frame_work[LISTFRAME_MOST_BYTES];
static listframe list_work;

static bool fake_send(void *context, uint16_t machine, const unsigned char *frame, uint32_t length) {
    fake_line *state = context;
    bookcopy_book out = {0};
    state->sent_count++;
    state->sent_machine = machine;
    if (bookcopy_wire_read(frame, length, &out) == BOOKCOPY_OFFER) state->sent_offers++;
    if (listframe_read(frame, length, &list_work) == LISTFRAME_OK && list_work.kind == LISTFRAME_PART) {
        if (state->sent_parts < QUEUE_MOST) state->sent_part_lens[state->sent_parts] = list_work.count;
        state->sent_parts++;
    }
    return true;
}

static uint32_t fake_take(void *context, uint16_t *machine, unsigned char frame[LISTFRAME_MOST_BYTES]) {
    fake_line *state = context;
    uint32_t index;
    state->take_calls++;
    if (state->flood) {
        *machine = 2;
        memset(frame, 0, BOOKCOPY_WIRE_BYTES);
        return BOOKCOPY_WIRE_BYTES;
    }
    if (state->queue_pos >= state->queued) return 0;
    index = state->queue_pos++;
    *machine = state->queue_from[index];
    memcpy(frame, state->queue_bytes[index], state->queue_len[index]);
    return state->queue_len[index];
}

static bool fake_copied(void *context, const keyring_book_copied *event) {
    fake_line *state = context;
    state->copied_calls++;
    if (state->refuse_copied > 0u) {
        state->refuse_copied--;
        return false;
    }
    state->last_event = *event;
    state->event_count++;
    return true;
}

static void queue_frame(uint16_t from, const unsigned char *frame, uint32_t length) {
    if (line.queued >= QUEUE_MOST) return;
    line.queue_from[line.queued] = from;
    line.queue_len[line.queued] = length;
    memcpy(line.queue_bytes[line.queued], frame, length);
    line.queued++;
}

static const bookcopy_line_ops fake_line_ops = {.send = fake_send, .take = fake_take};
static const bookcopy_told_ops fake_told_ops = {.copied = fake_copied};

static bool start_sender(void) {
    bookcopy_config config = {
        .files = simfs_port(&disk),
        .name = core_str_from_cstr("keybook"),
        .line = {&line, &fake_line_ops},
        .machines = {2},
        .machine_count = 1u,
    };
    bookcopy_told told = {&line, &fake_told_ops};
    memset(&line, 0, sizeof line);
    if (!simfs_init(&disk, (simfs_storage){storage, sizeof storage}, 8, MEDIUM_BYTES + 4096u)) return false;
    return bookcopy_sender_init(&sender, &config, &told);
}

static bool write_file(const unsigned char *bytes, uint32_t size) {
    ports_kfs_t files = simfs_port(&disk);
    return files.ops->replace(files.ctx, core_str_from_cstr("keybook"), (ports_bytes_t){bytes, size}, 0600) == PORTS_KFS_OK;
}

static void t_only_the_right_file_is_offered(ctest_t *test) {
    bookcopy_book book = {0};
    bookcopy_book bad = {0};
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, SMALL_BYTES, 1));
    book.number = 7;
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &bad), BOOKCOPY_BAD_BOOK);
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_NOT_READ);
    book_bytes[10] ^= 1u;
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OTHER_FILE);
    book_bytes[10] ^= 1u;
    CHECK(test, write_file(book_bytes, SMALL_BYTES - 1u));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OTHER_FILE);
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    bad = book;
    bad.number = 6;
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &bad), BOOKCOPY_OLD_NUMBER);
    CHECK_EQ_U64(test, sender.book.number, 7);
    CHECK(test, sender.active);
}

static void check_bad_machines_and_name(ctest_t *test, const bookcopy_config *base) {
    static char long_name[BOOKCOPY_NAME_MOST + 2u];
    bookcopy_told told = {&line, &fake_told_ops};
    bookcopy_config config = *base;
    memset(long_name, 'a', sizeof long_name);
    config.machine_count = 0;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.machine_count = BOOKCOPY_MACHINES + 1u;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.machine_count = 2;
    config.machines[0] = 2;
    config.machines[1] = 2;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.machines[1] = 3;
    config.name = (core_str_t){long_name, 0};
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.name = (core_str_t){long_name, BOOKCOPY_NAME_MOST + 1u};
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.name = (core_str_t){long_name, BOOKCOPY_NAME_MOST};
    CHECK(test, bookcopy_sender_init(&sender, &config, &told));
}

static void t_a_setup_with_a_hole_is_refused(ctest_t *test) {
    bookcopy_told told = {&line, &fake_told_ops};
    bookcopy_line_ops no_send = {NULL, fake_take};
    bookcopy_line_ops no_take = {fake_send, NULL};
    bookcopy_told_ops no_copied = {NULL};
    bookcopy_config base;
    bookcopy_config config;
    CHECK(test, start_sender());
    base = sender.config;
    config = base;
    config.line.ops = NULL;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.line.ops = &no_send;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config.line.ops = &no_take;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &told));
    config = base;
    CHECK(test, !bookcopy_sender_init(&sender, &config, &(bookcopy_told){&line, NULL}));
    CHECK(test, !bookcopy_sender_init(&sender, &config, &(bookcopy_told){&line, &no_copied}));
    check_bad_machines_and_name(test, &base);
}

static void t_an_offer_comes_each_second(ctest_t *test) {
    static const uint64_t times[6] = {0, 1, 999, 1000, 1999, 2000};
    bookcopy_book book = {0};
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, SMALL_BYTES, 1));
    book.number = 7;
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    for (uint32_t index = 0; index < 6u; index++) {
        bookcopy_sender_turn(&sender, times[index]);
    }
    CHECK_EQ_U64(test, line.sent_offers, 3);
}

typedef struct ask_case {
    uint16_t from;
    const uint8_t *digest;
    uint64_t begin;
    uint32_t want;
} ask_case;

static void send_ask_case(ctest_t *test, const ask_case *item) {
    uint32_t length = 0;
    line.sent_parts = 0;
    memset(&list_work, 0, sizeof list_work);
    list_work.kind = LISTFRAME_ASK;
    memcpy(list_work.body.ask.digest, item->digest, BOOKCOPY_DIGEST_BYTES);
    list_work.body.ask.begin = item->begin;
    CHECK_EQ_I64(test, listframe_write(frame_work, &length, &list_work), LISTFRAME_OK);
    queue_frame(item->from, frame_work, length);
    bookcopy_sender_turn(&sender, 1);
    CHECK_EQ_U64(test, line.sent_parts, item->want);
}

static void t_an_ask_gets_sixteen_parts(ctest_t *test) {
    bookcopy_book book = {0};
    uint8_t other[BOOKCOPY_DIGEST_BYTES] = {1};
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, MEDIUM_BYTES, 1));
    book.number = 7;
    CHECK(test, write_file(book_bytes, MEDIUM_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    send_ask_case(test, &(ask_case){2, book.digest, 0, 16});
    send_ask_case(test, &(ask_case){2, book.digest, 63488, 2});
    CHECK_EQ_U64(test, line.sent_part_lens[0], 3968);
    CHECK_EQ_U64(test, line.sent_part_lens[1], 2392);
    send_ask_case(test, &(ask_case){2, book.digest, 67456, 1});
    send_ask_case(test, &(ask_case){2, book.digest, 1, 0});
    send_ask_case(test, &(ask_case){2, book.digest, MEDIUM_BYTES, 0});
    send_ask_case(test, &(ask_case){2, other, 0, 0});
    send_ask_case(test, &(ask_case){9, book.digest, 0, 0});
}

static void queue_have(const bookcopy_book *book) {
    (void)bookcopy_wire_write(frame_work, BOOKCOPY_HAVE, book);
    queue_frame(2, frame_work, BOOKCOPY_WIRE_BYTES);
}

static void queue_wrong_haves(const bookcopy_book *book) {
    bookcopy_book wrong = *book;
    wrong.number = 6;
    queue_have(&wrong);
    wrong = *book;
    wrong.digest[0] ^= 1u;
    queue_have(&wrong);
    wrong = *book;
    wrong.bytes -= 1u;
    queue_have(&wrong);
}

static void t_only_the_same_book_counts(ctest_t *test) {
    static const uint8_t zeros[6] = {0};
    bookcopy_book book = {0};
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, SMALL_BYTES, 1));
    book.number = 7;
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    queue_wrong_haves(&book);
    bookcopy_sender_turn(&sender, 0);
    CHECK_EQ_U64(test, bookcopy_sender_waiting(&sender), 1);
    CHECK_EQ_U64(test, line.event_count, 0);
    queue_have(&book);
    queue_have(&book);
    bookcopy_sender_turn(&sender, 1);
    CHECK_EQ_U64(test, bookcopy_sender_waiting(&sender), 0);
    CHECK_EQ_U64(test, line.event_count, 1);
    CHECK(test, memcmp(line.last_event.digest, book.digest, BOOKCOPY_DIGEST_BYTES) == 0);
    CHECK_EQ_U64(test, line.last_event.number, 7);
    CHECK_EQ_U64(test, line.last_event.machine, 2);
    CHECK(test, memcmp(line.last_event.reserved, zeros, sizeof zeros) == 0);
}

static void t_an_event_that_is_not_taken_comes_again(ctest_t *test) {
    bookcopy_book book = {0};
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, SMALL_BYTES, 1));
    book.number = 7;
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    line.refuse_copied = 2;
    queue_have(&book);
    bookcopy_sender_turn(&sender, 0);
    bookcopy_sender_turn(&sender, 1);
    bookcopy_sender_turn(&sender, 2);
    bookcopy_sender_turn(&sender, 3);
    CHECK_EQ_U64(test, line.copied_calls, 3);
    CHECK_EQ_U64(test, line.event_count, 1);
}

static void t_a_flood_does_not_hold_the_turn(ctest_t *test) {
    bookcopy_book book = {0};
    bookcopy_config recv_config;
    CHECK(test, start_sender());
    CHECK(test, bookcopy_kit_make(&book, book_bytes, SMALL_BYTES, 1));
    book.number = 7;
    CHECK(test, write_file(book_bytes, SMALL_BYTES));
    CHECK_EQ_I64(test, bookcopy_sender_offer(&sender, &book), BOOKCOPY_OFFERED);
    line.flood = true;
    line.take_calls = 0;
    bookcopy_sender_turn(&sender, 0);
    CHECK_EQ_U64(test, line.take_calls, BOOKCOPY_TAKES);
    recv_config = sender.config;
    CHECK(test, bookcopy_receiver_open(&receiver, &recv_config));
    line.take_calls = 0;
    bookcopy_receiver_turn(&receiver, 0);
    CHECK_EQ_U64(test, line.take_calls, BOOKCOPY_TAKES);
}

CTEST_SUITE("bookcopy_send",
            {"only_the_right_file_is_offered", t_only_the_right_file_is_offered},
            {"a_setup_with_a_hole_is_refused", t_a_setup_with_a_hole_is_refused},
            {"an_offer_comes_each_second", t_an_offer_comes_each_second},
            {"an_ask_gets_sixteen_parts", t_an_ask_gets_sixteen_parts},
            {"only_the_same_book_counts", t_only_the_same_book_counts},
            {"an_event_that_is_not_taken_comes_again", t_an_event_that_is_not_taken_comes_again},
            {"a_flood_does_not_hold_the_turn", t_a_flood_does_not_hold_the_turn})

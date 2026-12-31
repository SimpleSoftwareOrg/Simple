#ifndef LIB_DRV_BOOKCOPY_BOOKCOPY_H
#define LIB_DRV_BOOKCOPY_BOOKCOPY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/listframe/listframe.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"

enum {
    BOOKCOPY_MACHINES = 4,
    BOOKCOPY_BOOK_BYTES = 1179648,
    BOOKCOPY_PIECES = 298,
    BOOKCOPY_WORDS = 5,
    BOOKCOPY_PIECES_OF_WORD = 64,
    BOOKCOPY_DIGEST_BYTES = 32,
    BOOKCOPY_NAME_MOST = 57,
    BOOKCOPY_FILES = 4,
    BOOKCOPY_WINDOW = 16,
    BOOKCOPY_TAKES = 64,
    BOOKCOPY_OFFER_MS = 1000,
    BOOKCOPY_ASK_MS = 200,
    BOOKCOPY_QUIET_MS = 5000
};

typedef enum bookcopy_rc {
    BOOKCOPY_OFFERED = 0,
    BOOKCOPY_BAD_BOOK,
    BOOKCOPY_OLD_NUMBER,
    BOOKCOPY_NOT_READ,
    BOOKCOPY_OTHER_FILE
} bookcopy_rc;

typedef enum bookcopy_there {
    BOOKCOPY_WAITS = 0,
    BOOKCOPY_HAS,
    BOOKCOPY_TOLD
} bookcopy_there;

typedef struct bookcopy_book {
    uint8_t digest[BOOKCOPY_DIGEST_BYTES];
    uint64_t number;
    uint32_t bytes;
    uint32_t zero;
} bookcopy_book;

typedef struct bookcopy_line_ops {
    bool (*send)(void *context, uint16_t machine, const unsigned char *frame, uint32_t length);
    uint32_t (*take)(void *context, uint16_t *machine, unsigned char frame[LISTFRAME_MOST_BYTES]);
} bookcopy_line_ops;

typedef struct bookcopy_line {
    void *context;
    const bookcopy_line_ops *ops;
} bookcopy_line;

typedef struct bookcopy_config {
    ports_kfs_t files;
    core_str_t name;
    bookcopy_line line;
    uint16_t machines[BOOKCOPY_MACHINES];
    uint32_t machine_count;
} bookcopy_config;

typedef struct bookcopy_told_ops {
    bool (*copied)(void *context, const keyring_book_copied *event);
} bookcopy_told_ops;

typedef struct bookcopy_told {
    void *context;
    const bookcopy_told_ops *ops;
} bookcopy_told;

typedef struct bookcopy_peer {
    uint64_t offered_ms;
    bookcopy_there there;
    bool offered;
} bookcopy_peer;

typedef struct bookcopy_frames {
    listframe read;
    listframe write;
    unsigned char came[LISTFRAME_MOST_BYTES];
    unsigned char goes[LISTFRAME_MOST_BYTES];
} bookcopy_frames;

typedef struct bookcopy_sender {
    bookcopy_config config;
    bookcopy_told told;
    bookcopy_book book;
    bookcopy_peer peers[BOOKCOPY_MACHINES];
    bool ready;
    bool active;
    bookcopy_frames frames;
    unsigned char bytes[BOOKCOPY_BOOK_BYTES];
} bookcopy_sender;

typedef struct bookcopy_receiver {
    bookcopy_config config;
    bookcopy_book held;
    bookcopy_book coming;
    uint64_t marks[BOOKCOPY_WORDS];
    uint64_t asked_ms;
    uint64_t news_ms;
    uint32_t asked_to;
    uint32_t missing;
    uint16_t source;
    bool ready;
    bool has_file;
    bool collects;
    char names[BOOKCOPY_FILES][PORTS_KFS_NAME_MAX + 1u];
    bookcopy_frames frames;
    unsigned char bytes[BOOKCOPY_BOOK_BYTES];
    unsigned char spare[BOOKCOPY_BOOK_BYTES];
} bookcopy_receiver;

_Static_assert(sizeof(bookcopy_book) == 48, "a book is named without hidden bytes");
_Static_assert(BOOKCOPY_PIECES * LISTFRAME_PIECE_BYTES >= BOOKCOPY_BOOK_BYTES && BOOKCOPY_WORDS * BOOKCOPY_PIECES_OF_WORD >= BOOKCOPY_PIECES,
               "each piece has a mark");

__attribute__((warn_unused_result)) bool bookcopy_sender_init(bookcopy_sender *sender, const bookcopy_config *config, const bookcopy_told *told);
__attribute__((warn_unused_result)) bookcopy_rc bookcopy_sender_offer(bookcopy_sender *sender, const bookcopy_book *book);
void bookcopy_sender_turn(bookcopy_sender *sender, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t bookcopy_sender_waiting(const bookcopy_sender *sender);

__attribute__((warn_unused_result)) bool bookcopy_receiver_open(bookcopy_receiver *receiver, const bookcopy_config *config);
void bookcopy_receiver_turn(bookcopy_receiver *receiver, uint64_t now_ms);

#endif

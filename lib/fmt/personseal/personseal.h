#ifndef LIB_FMT_PERSONSEAL_PERSONSEAL_H
#define LIB_FMT_PERSONSEAL_PERSONSEAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    PERSONSEAL_KEY_BYTES = 32,
    PERSONSEAL_NONCE_BYTES = 12,
    PERSONSEAL_SUM_BYTES = 16,
    PERSONSEAL_ADDED_BYTES = PERSONSEAL_NONCE_BYTES + PERSONSEAL_SUM_BYTES,
    PERSONSEAL_SPARE_BYTES = 40,
    PERSONSEAL_DIGEST_BYTES = 32,
    PERSONSEAL_PIECE_BYTES = 16384
};

enum { PERSONSEAL_OF_PERSON = 1, PERSONSEAL_OF_INVITATION = 2, PERSONSEAL_OF_WAITING = 3 };

enum {
    PERSONSEAL_ADDRESS = 1,
    PERSONSEAL_NAME = 2,
    PERSONSEAL_PASSKEY_NAME = 3,
    PERSONSEAL_KEYRING_NAME = 4,
    PERSONSEAL_NOTICE_TITLE = 5,
    PERSONSEAL_NOTICE_WORDS = 6,
    PERSONSEAL_ANSWER_NOTE = 7,
    PERSONSEAL_AGENT_TALK = 8,
    PERSONSEAL_MESSAGE = 9,
    PERSONSEAL_MESSAGE_ANSWER = 10,
    PERSONSEAL_FIRST_LINE = 11,
    PERSONSEAL_QUESTION = 12,
    PERSONSEAL_REQUEST_WORDS = 13,
    PERSONSEAL_STANDING_YES = 14,
    PERSONSEAL_PROOF = 15,
    PERSONSEAL_REMARK = 16,
    PERSONSEAL_REASON = 17,
    PERSONSEAL_PURSE_NAME = 18,
    PERSONSEAL_FILE_PIECE = 19,
    PERSONSEAL_TEXT_SORTS = 19
};

enum {
    PERSONSEAL_ADDRESS_MOST = 254,
    PERSONSEAL_NAME_MOST = 128,
    PERSONSEAL_PASSKEY_NAME_MOST = 40,
    PERSONSEAL_KEYRING_NAME_MOST = 64,
    PERSONSEAL_NOTICE_TITLE_MOST = 96,
    PERSONSEAL_NOTICE_WORDS_MOST = 480,
    PERSONSEAL_ANSWER_NOTE_MOST = 2000,
    PERSONSEAL_AGENT_TALK_MOST = 4096,
    PERSONSEAL_MESSAGE_MOST = 4096,
    PERSONSEAL_MESSAGE_ANSWER_MOST = 16384,
    PERSONSEAL_FIRST_LINE_MOST = 96,
    PERSONSEAL_QUESTION_MOST = 4096,
    PERSONSEAL_REQUEST_WORDS_MOST = PERSONSEAL_PIECE_BYTES,
    PERSONSEAL_STANDING_YES_MOST = 500,
    PERSONSEAL_PROOF_MOST = PERSONSEAL_PIECE_BYTES,
    PERSONSEAL_REMARK_MOST = 2000,
    PERSONSEAL_REASON_MOST = 2048,
    PERSONSEAL_PURSE_NAME_MOST = 64,
    PERSONSEAL_FILE_PIECE_MOST = PERSONSEAL_PIECE_BYTES,
    PERSONSEAL_TEXT_MOST = 16384
};

typedef enum {
    PERSONSEAL_OK = 0,
    PERSONSEAL_E_ARG,
    PERSONSEAL_E_LENGTH,
    PERSONSEAL_E_ROOM,
    PERSONSEAL_DAMAGED,
    PERSONSEAL_E_CIPHER
} personseal_rc;

typedef struct personseal_label {
    uint32_t key_number;
    uint8_t key_sort;
    uint8_t key_version;
    uint8_t text_sort;
} personseal_label;

typedef struct personseal_key {
    const uint8_t *bytes;
    const uint8_t *nonce;
} personseal_key;

typedef struct personseal_room {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
} personseal_room;

typedef struct personseal_pieces {
    core_str_t piece;
    personseal_room part;
    core_str_t rest;
    personseal_room *whole;
    size_t joined;
    bool sealing;
} personseal_pieces;

__attribute__((warn_unused_result)) size_t personseal_most(uint8_t text_sort);

__attribute__((warn_unused_result)) personseal_rc personseal_seal(personseal_key key, const personseal_label *label, core_str_t text, personseal_room *sealed);

__attribute__((warn_unused_result)) personseal_rc personseal_open(const uint8_t key[PERSONSEAL_KEY_BYTES], const personseal_label *label, core_str_t sealed,
                                                                  personseal_room *text);

__attribute__((warn_unused_result)) size_t personseal_sealed_bytes(size_t text_bytes);
__attribute__((warn_unused_result)) size_t personseal_opened_bytes(size_t sealed_bytes);

__attribute__((warn_unused_result)) personseal_rc personseal_pieces_seal(personseal_pieces *pieces, core_str_t text, personseal_room *sealed);
__attribute__((warn_unused_result)) personseal_rc personseal_pieces_open(personseal_pieces *pieces, core_str_t sealed, personseal_room *text);
__attribute__((warn_unused_result)) bool personseal_pieces_next(personseal_pieces *pieces);

__attribute__((warn_unused_result)) bool personseal_digest(const uint8_t key[PERSONSEAL_KEY_BYTES], core_str_t address,
                                                           uint8_t digest[PERSONSEAL_DIGEST_BYTES]);

#endif

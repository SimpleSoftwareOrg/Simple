#ifndef SYSTEMS_FACTORY_CREW_DESK_CATALOG_CREW_DESK_RECORDS_H
#define SYSTEMS_FACTORY_CREW_DESK_CATALOG_CREW_DESK_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CREW_CHAT_DIGEST_BYTES = 32,
    CREW_CHAT_SEAL_ROOM = 40,
    CREW_CHAT_WORDS_MOST = 4096,
    CREW_CHAT_ANSWER_MOST = 16384,
    CREW_CHAT_WORDS_HELD_MOST = CREW_CHAT_WORDS_MOST + CREW_CHAT_SEAL_ROOM,
    CREW_CHAT_ANSWER_HELD_MOST = CREW_CHAT_ANSWER_MOST + CREW_CHAT_SEAL_ROOM
};

enum {
    CREW_CHAT_PICTURES_MOST = 3,
    CREW_CHAT_PIECES_MOST = 20,
    CREW_CHAT_CARDS_MOST = 6,
    CREW_CHAT_ATTEMPTS_MOST = 32,
    CREW_CHAT_DEVICE_MOST = 32
};

enum { CREW_CHAT_PLAIN_WORDS = 0, CREW_CHAT_SEAL_MOST = 255 };

enum {
    CREW_CHAT_DEVICE_NOT_KNOWN = 0,
    CREW_CHAT_DEVICE_COMPUTER = 1,
    CREW_CHAT_DEVICE_PHONE = 2,
    CREW_CHAT_DEVICE_TABLET = 3
};

enum { CREW_CHAT_BY_PERSON = 1, CREW_CHAT_BY_FACTORY = 2 };

enum { CREW_CHAT_FROM_OWNER = 1, CREW_CHAT_FROM_USER = 2, CREW_CHAT_FROM_FACTORY = 3, CREW_CHAT_FROM_FOREIGN = 4 };

enum {
    CREW_CHAT_STOPPED = 1,
    CREW_CHAT_NO_ACCOUNT = 2,
    CREW_CHAT_ACCOUNT_EMPTY = 3,
    CREW_CHAT_NEEDS_KEY = 4,
    CREW_CHAT_TOO_LATE = 5,
    CREW_CHAT_FAULT = 6,
    CREW_CHAT_TALK_CLOSED = 7
};

enum { CREW_CHAT_CLOSED_BY_PERSON = 1, CREW_CHAT_CLOSED_QUIET = 2, CREW_CHAT_PERSON_GONE = 3 };

typedef struct crew_chat_picture {
    uint8_t digest[CREW_CHAT_DIGEST_BYTES];
} crew_chat_picture;

typedef struct crew_chat_piece {
    uint8_t words_digest[CREW_CHAT_DIGEST_BYTES];
    uint32_t words_bytes;
    uint8_t by_whom;
    uint8_t words_seal;
    uint8_t pictures;
    uint8_t reserved;
} crew_chat_piece;

typedef struct crew_chat_opened {
    uint64_t person;
    uint64_t item;
    uint32_t project;
    uint8_t reserved[4];
} crew_chat_opened;

typedef struct crew_chat_said {
    uint64_t talk;
    uint64_t person;
    uint64_t item;
    uint8_t words_digest[CREW_CHAT_DIGEST_BYTES];
    uint32_t words_bytes;
    uint8_t pictures;
    uint8_t device;
    uint8_t words_seal;
    uint8_t reserved;
} crew_chat_said;

typedef struct crew_chat_answer_wanted {
    uint64_t talk;
    uint64_t said;
    uint64_t item;
    uint8_t entries;
    uint8_t attempt;
    uint8_t reserved[6];
} crew_chat_answer_wanted;

typedef struct crew_chat_answered {
    uint64_t talk;
    uint64_t said;
    uint64_t run;
    uint8_t words_digest[CREW_CHAT_DIGEST_BYTES];
    uint32_t words_bytes;
    uint8_t cards;
    uint8_t worst_origin;
    uint8_t words_seal;
    uint8_t reserved;
} crew_chat_answered;

typedef struct crew_chat_unanswered {
    uint64_t talk;
    uint64_t said;
    uint64_t run;
    int64_t until_us;
    uint8_t reason;
    uint8_t reserved[7];
} crew_chat_unanswered;

typedef struct crew_chat_packed {
    uint64_t talk;
    uint64_t first_entry;
    uint64_t last_entry;
    uint8_t page_digest[CREW_CHAT_DIGEST_BYTES];
    uint8_t before_digest[CREW_CHAT_DIGEST_BYTES];
} crew_chat_packed;

typedef struct crew_chat_closed {
    uint64_t talk;
    uint64_t person;
    uint8_t why;
    uint8_t reserved[7];
} crew_chat_closed;

_Static_assert(sizeof(crew_chat_picture) == 32, "crew_chat_picture is 32 bytes");
_Static_assert(offsetof(crew_chat_picture, digest) == 0, "crew_chat_picture.digest is at 0");

_Static_assert(sizeof(crew_chat_piece) == 40, "crew_chat_piece is 40 bytes");
_Static_assert(offsetof(crew_chat_piece, words_digest) == 0, "crew_chat_piece.words_digest is at 0");
_Static_assert(offsetof(crew_chat_piece, words_bytes) == 32, "crew_chat_piece.words_bytes is at 32");
_Static_assert(offsetof(crew_chat_piece, by_whom) == 36, "crew_chat_piece.by_whom is at 36");
_Static_assert(offsetof(crew_chat_piece, words_seal) == 37, "crew_chat_piece.words_seal is at 37");
_Static_assert(offsetof(crew_chat_piece, pictures) == 38, "crew_chat_piece.pictures is at 38");
_Static_assert(offsetof(crew_chat_piece, reserved) == 39, "crew_chat_piece.reserved is at 39");

_Static_assert(sizeof(crew_chat_opened) == 24, "crew_chat_opened is 24 bytes");
_Static_assert(offsetof(crew_chat_opened, person) == 0, "crew_chat_opened.person is at 0");
_Static_assert(offsetof(crew_chat_opened, item) == 8, "crew_chat_opened.item is at 8");
_Static_assert(offsetof(crew_chat_opened, project) == 16, "crew_chat_opened.project is at 16");
_Static_assert(offsetof(crew_chat_opened, reserved) == 20, "crew_chat_opened.reserved is at 20");

_Static_assert(sizeof(crew_chat_said) == 64, "crew_chat_said is 64 bytes");
_Static_assert(offsetof(crew_chat_said, talk) == 0, "crew_chat_said.talk is at 0");
_Static_assert(offsetof(crew_chat_said, person) == 8, "crew_chat_said.person is at 8");
_Static_assert(offsetof(crew_chat_said, item) == 16, "crew_chat_said.item is at 16");
_Static_assert(offsetof(crew_chat_said, words_digest) == 24, "crew_chat_said.words_digest is at 24");
_Static_assert(offsetof(crew_chat_said, words_bytes) == 56, "crew_chat_said.words_bytes is at 56");
_Static_assert(offsetof(crew_chat_said, pictures) == 60, "crew_chat_said.pictures is at 60");
_Static_assert(offsetof(crew_chat_said, device) == 61, "crew_chat_said.device is at 61");
_Static_assert(offsetof(crew_chat_said, words_seal) == 62, "crew_chat_said.words_seal is at 62");
_Static_assert(offsetof(crew_chat_said, reserved) == 63, "crew_chat_said.reserved is at 63");

_Static_assert(sizeof(crew_chat_answer_wanted) == 32, "crew_chat_answer_wanted is 32 bytes");
_Static_assert(offsetof(crew_chat_answer_wanted, talk) == 0, "crew_chat_answer_wanted.talk is at 0");
_Static_assert(offsetof(crew_chat_answer_wanted, said) == 8, "crew_chat_answer_wanted.said is at 8");
_Static_assert(offsetof(crew_chat_answer_wanted, item) == 16, "crew_chat_answer_wanted.item is at 16");
_Static_assert(offsetof(crew_chat_answer_wanted, entries) == 24, "crew_chat_answer_wanted.entries is at 24");
_Static_assert(offsetof(crew_chat_answer_wanted, attempt) == 25, "crew_chat_answer_wanted.attempt is at 25");
_Static_assert(offsetof(crew_chat_answer_wanted, reserved) == 26, "crew_chat_answer_wanted.reserved is at 26");

_Static_assert(sizeof(crew_chat_answered) == 64, "crew_chat_answered is 64 bytes");
_Static_assert(offsetof(crew_chat_answered, talk) == 0, "crew_chat_answered.talk is at 0");
_Static_assert(offsetof(crew_chat_answered, said) == 8, "crew_chat_answered.said is at 8");
_Static_assert(offsetof(crew_chat_answered, run) == 16, "crew_chat_answered.run is at 16");
_Static_assert(offsetof(crew_chat_answered, words_digest) == 24, "crew_chat_answered.words_digest is at 24");
_Static_assert(offsetof(crew_chat_answered, words_bytes) == 56, "crew_chat_answered.words_bytes is at 56");
_Static_assert(offsetof(crew_chat_answered, cards) == 60, "crew_chat_answered.cards is at 60");
_Static_assert(offsetof(crew_chat_answered, worst_origin) == 61, "crew_chat_answered.worst_origin is at 61");
_Static_assert(offsetof(crew_chat_answered, words_seal) == 62, "crew_chat_answered.words_seal is at 62");
_Static_assert(offsetof(crew_chat_answered, reserved) == 63, "crew_chat_answered.reserved is at 63");

_Static_assert(sizeof(crew_chat_unanswered) == 40, "crew_chat_unanswered is 40 bytes");
_Static_assert(offsetof(crew_chat_unanswered, talk) == 0, "crew_chat_unanswered.talk is at 0");
_Static_assert(offsetof(crew_chat_unanswered, said) == 8, "crew_chat_unanswered.said is at 8");
_Static_assert(offsetof(crew_chat_unanswered, run) == 16, "crew_chat_unanswered.run is at 16");
_Static_assert(offsetof(crew_chat_unanswered, until_us) == 24, "crew_chat_unanswered.until_us is at 24");
_Static_assert(offsetof(crew_chat_unanswered, reason) == 32, "crew_chat_unanswered.reason is at 32");
_Static_assert(offsetof(crew_chat_unanswered, reserved) == 33, "crew_chat_unanswered.reserved is at 33");

_Static_assert(sizeof(crew_chat_packed) == 88, "crew_chat_packed is 88 bytes");
_Static_assert(offsetof(crew_chat_packed, talk) == 0, "crew_chat_packed.talk is at 0");
_Static_assert(offsetof(crew_chat_packed, first_entry) == 8, "crew_chat_packed.first_entry is at 8");
_Static_assert(offsetof(crew_chat_packed, last_entry) == 16, "crew_chat_packed.last_entry is at 16");
_Static_assert(offsetof(crew_chat_packed, page_digest) == 24, "crew_chat_packed.page_digest is at 24");
_Static_assert(offsetof(crew_chat_packed, before_digest) == 56, "crew_chat_packed.before_digest is at 56");

_Static_assert(sizeof(crew_chat_closed) == 24, "crew_chat_closed is 24 bytes");
_Static_assert(offsetof(crew_chat_closed, talk) == 0, "crew_chat_closed.talk is at 0");
_Static_assert(offsetof(crew_chat_closed, person) == 8, "crew_chat_closed.person is at 8");
_Static_assert(offsetof(crew_chat_closed, why) == 16, "crew_chat_closed.why is at 16");
_Static_assert(offsetof(crew_chat_closed, reserved) == 17, "crew_chat_closed.reserved is at 17");

extern const ev_entry crew_chat_opened_entry;
extern const ev_entry crew_chat_said_entry;
extern const ev_entry crew_chat_answer_wanted_entry;
extern const ev_entry crew_chat_answered_entry;
extern const ev_entry crew_chat_unanswered_entry;
extern const ev_entry crew_chat_packed_entry;
extern const ev_entry crew_chat_closed_entry;

#endif

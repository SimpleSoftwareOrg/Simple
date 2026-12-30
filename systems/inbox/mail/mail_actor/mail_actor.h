#ifndef SYSTEMS_INBOX_MAIL_MAIL_ACTOR_MAIL_ACTOR_H
#define SYSTEMS_INBOX_MAIL_MAIL_ACTOR_MAIL_ACTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    MAIL_ACTOR_RECIPIENTS_CAP = 256,
    MAIL_ACTOR_IN_FLIGHT_CAP = 16,
    MAIL_ACTOR_CHANNEL_TELEGRAM = 1,
    MAIL_ACTOR_CHANNEL_REVIEWS = 2,
    MAIL_ACTOR_CHANNEL_PAGE_MESSAGE = 3,
    MAIL_ACTOR_CHANNEL_PAGE_COMMENT = 4,
    MAIL_ACTOR_CHANNEL_INSTAGRAM_MESSAGE = 5,
    MAIL_ACTOR_CHANNEL_INSTAGRAM_COMMENT = 6,
    MAIL_ACTOR_TELEGRAM_TEXT_MAX = 8192,
    MAIL_ACTOR_TELEGRAM_CHAT_MAX = 20,
    MAIL_ACTOR_REVIEW_NAME_MAX = MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES
};

typedef struct mail_actor_recipient {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    uint32_t blob_bytes;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[10];
} mail_actor_recipient;

typedef struct mail_actor_flight {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint64_t send_seq;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[6];
} mail_actor_flight;

typedef struct mail_actor_book {
    mail_actor_recipient recipients[MAIL_ACTOR_RECIPIENTS_CAP];
    mail_actor_flight flights[MAIL_ACTOR_IN_FLIGHT_CAP];
    uint64_t next_seq;
    uint32_t recipient_count;
    uint32_t flight_count;
    uint32_t refused_count;
    uint32_t unsupported_count;
    uint32_t sent_count;
    uint32_t failed_count;
    uint32_t unknown_count;
    uint32_t cancelled_count;
} mail_actor_book;

typedef struct mail_actor_state {
    mail_actor_book book;
} mail_actor_state;

_Static_assert(sizeof(mail_actor_recipient) == 96, "mail_actor_recipient is 96 bytes");
_Static_assert(sizeof(mail_actor_flight) == 48, "mail_actor_flight is 48 bytes");
_Static_assert(sizeof(mail_actor_book) == 25384, "mail_actor_book is 25384 bytes");
_Static_assert(sizeof(mail_actor_state) == 25384, "mail_actor_state is 25384 bytes");

extern const ev_module mail_actor_module;

__attribute__((warn_unused_result)) const mail_actor_recipient *mail_actor_find_recipient(const mail_actor_book *book,
                                                                                          const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) const mail_actor_flight *mail_actor_find_flight(const mail_actor_book *book,
                                                                                    const uint8_t reply_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) const mail_actor_flight *mail_actor_flight_for_thread(const mail_actor_book *book,
                                                                                          const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) const char *mail_actor_reason_text(uint8_t reason);
__attribute__((warn_unused_result)) const char *mail_actor_unsupported_text(void);

#endif

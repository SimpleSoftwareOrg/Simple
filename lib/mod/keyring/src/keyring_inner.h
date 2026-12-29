#ifndef LIB_MOD_KEYRING_SRC_KEYRING_INNER_H
#define LIB_MOD_KEYRING_SRC_KEYRING_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/keyring/keyring.h"

enum { KEYRING_TRIES_MOST = 32 };

typedef struct keyring_lists {
    const keyring_keys *keys;
    const keyring_openers *openers;
    const keyring_waiting *waiting;
    const keyring_book *book;
    const keyring_agreed *agreed;
    const keyring_run *run;
} keyring_lists;

typedef struct keyring_present {
    uint32_t openers;
    uint32_t machines;
    uint32_t papers;
} keyring_present;

typedef struct keyring_leaver {
    uint64_t since_seq;
    uint16_t opener;
    uint8_t why;
    uint8_t form;
} keyring_leaver;

__attribute__((warn_unused_result)) const keyring_opener *keyring_opener_of(const keyring_openers *openers, uint32_t opener);
__attribute__((warn_unused_result)) keyring_present keyring_present_in(const keyring_openers *openers);
__attribute__((warn_unused_result)) uint32_t keyring_bit(uint32_t opener);
__attribute__((warn_unused_result)) uint16_t keyring_free_number(const keyring_lists *lists);
__attribute__((warn_unused_result)) bool keyring_may_add(const keyring_openers *openers, const keyring_asked *asked);
__attribute__((warn_unused_result)) bool keyring_may_leave(const keyring_openers *openers, uint32_t opener, uint8_t why);

__attribute__((warn_unused_result)) bool keyring_question_good(const keyring_opener_asked *event, uint32_t tail_bytes);
void keyring_write_asked(keyring_asked *row, uint64_t asked, const keyring_opener_asked *event, const unsigned char *tail);
__attribute__((warn_unused_result)) uint32_t keyring_waiting_held(const keyring_waiting *waiting);
__attribute__((warn_unused_result)) uint32_t keyring_waiting_open(const keyring_waiting *waiting);
__attribute__((warn_unused_result)) const keyring_asked *keyring_asked_of(const keyring_waiting *waiting, uint64_t reference, uint64_t act);
__attribute__((warn_unused_result)) uint16_t keyring_act_kind(uint8_t kind);
__attribute__((warn_unused_result)) bool keyring_question_digest(const keyring_openers *openers, const keyring_asked *row, keyring_scratch *room,
                                                                 uint8_t digest[ACTS_DIGEST_BYTES]);

__attribute__((warn_unused_result)) uint32_t keyring_agreed_held(const keyring_agreed *agreed);
__attribute__((warn_unused_result)) bool keyring_agreed_takes(const keyring_agreed *agreed, const acts_accepted *event);
__attribute__((warn_unused_result)) clockwake_need keyring_need_of(uint32_t waits, int64_t time_us);

__attribute__((warn_unused_result)) uint32_t keyring_keys_held(const keyring_keys *keys);
__attribute__((warn_unused_result)) bool keyring_without_value(const keyring_key *row);
__attribute__((warn_unused_result)) bool keyring_all_stale(const keyring_key *row, uint8_t why);
__attribute__((warn_unused_result)) bool keyring_ever_stale(const keyring_key *row);
void keyring_mark_values(keyring_key *row, uint8_t why);
__attribute__((warn_unused_result)) uint8_t keyring_stale_after(const keyring_keys *keys, const keyring_key *row, const keyring_key_changed *event,
                                                                const unsigned char *name);
void keyring_remember_value(keyring_key *row);
__attribute__((warn_unused_result)) bool keyring_remember_late(keyring_key *row, const ev_head *head, const keyring_key_changed *event, uint8_t taken_out);
void keyring_spread_mark(keyring_keys *keys, const uint8_t *fingerprint, uint8_t why);

__attribute__((warn_unused_result)) bool keyring_book_takes(const keyring_book *book, const keyring_book_locked *event);
__attribute__((warn_unused_result)) bool keyring_told_again(const keyring_book *book, const keyring_book_locked *event);
__attribute__((warn_unused_result)) bool keyring_refused_as_old(const keyring_run *run, const keyring_book_not_locked *event);
__attribute__((warn_unused_result)) bool keyring_want_lock(const keyring_lists *lists, const keyring_present *after, uint8_t why, ev_out *out);

__attribute__((warn_unused_result)) bool keyring_ask_act(const keyring_openers *openers, uint64_t reference, keyring_scratch *room, ev_out *out);
__attribute__((warn_unused_result)) bool keyring_say_stale(const keyring_keys *keys, const keyring_leaver *leaver, ev_out *out);
__attribute__((warn_unused_result)) bool keyring_do_one(const keyring_lists *lists, keyring_scratch *room, const ev_head *head, ev_out *out);

#endif

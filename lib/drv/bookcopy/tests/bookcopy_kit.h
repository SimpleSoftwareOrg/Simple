#ifndef LIB_DRV_BOOKCOPY_TESTS_BOOKCOPY_KIT_H
#define LIB_DRV_BOOKCOPY_TESTS_BOOKCOPY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/bookcopy/bookcopy.h"
#include "lib/sim/netsim/netsim.h"
#include "lib/sim/simfs/simfs.h"

enum {
    BOOKCOPY_KIT_SENDER = 1,
    BOOKCOPY_KIT_FIRST_RECEIVER = 2,
    BOOKCOPY_KIT_MOST_RECEIVERS = 4,
    BOOKCOPY_KIT_HOSTS = 5,
    BOOKCOPY_KIT_DISK_FILES = 8,
    BOOKCOPY_KIT_DISK_LIMIT = 5000000,
    BOOKCOPY_KIT_DISK_ROOM = 5242880,
    BOOKCOPY_KIT_EVENTS = 16,
    BOOKCOPY_KIT_WATCHES = 8
};

typedef struct bookcopy_kit_slot {
    struct bookcopy_kit *kit;
    uint16_t machine;
    uint16_t host;
    uint16_t from_machine;
    uint32_t frame_len;
    bool has_frame;
    bool dead;
    unsigned char frame[LISTFRAME_MOST_BYTES];
} bookcopy_kit_slot;

typedef struct bookcopy_kit_watch {
    uint8_t digest[BOOKCOPY_DIGEST_BYTES];
    uint64_t parts_to[BOOKCOPY_KIT_HOSTS];
    bool used;
} bookcopy_kit_watch;

typedef struct bookcopy_kit {
    uint32_t receiver_count;
    uint64_t now_ms;
    uint64_t frames_sent;
    uint64_t offers_sent;
    uint64_t asks_sent;
    uint64_t parts_sent;
    uint64_t haves_sent;
    uint64_t have_count[BOOKCOPY_KIT_HOSTS];
    uint64_t last_have[BOOKCOPY_KIT_HOSTS];
    uint32_t event_count;
    keyring_book_copied events[BOOKCOPY_KIT_EVENTS];
    uint32_t watch_count;
    bookcopy_kit_watch watches[BOOKCOPY_KIT_WATCHES];
    netsim net;
    netsim_frame wire;
    simfs_t disks[BOOKCOPY_KIT_HOSTS];
    _Alignas(16) unsigned char storage[BOOKCOPY_KIT_HOSTS][BOOKCOPY_KIT_DISK_ROOM];
    bookcopy_kit_slot slots[BOOKCOPY_KIT_HOSTS];
    bookcopy_sender sender;
    bookcopy_receiver receivers[BOOKCOPY_KIT_MOST_RECEIVERS];
    unsigned char scratch[BOOKCOPY_BOOK_BYTES];
    unsigned char check_buf[BOOKCOPY_BOOK_BYTES];
    listframe frame_work;
    unsigned char frame_bytes[LISTFRAME_MOST_BYTES];
} bookcopy_kit;

void bookcopy_kit_fill(unsigned char *bytes, uint32_t size, uint8_t seed);
__attribute__((warn_unused_result)) bool bookcopy_kit_make(bookcopy_book *book, unsigned char *bytes, uint32_t size, uint8_t seed);
__attribute__((warn_unused_result)) bool bookcopy_kit_init(bookcopy_kit *kit, uint32_t receiver_count, uint64_t seed);
__attribute__((warn_unused_result)) bool bookcopy_kit_open_sender(bookcopy_kit *kit);
__attribute__((warn_unused_result)) bool bookcopy_kit_open_receiver(bookcopy_kit *kit, uint32_t index);
__attribute__((warn_unused_result)) bool bookcopy_kit_set_link(bookcopy_kit *kit, uint16_t from_host, uint16_t into_host, const netsim_link *link);
__attribute__((warn_unused_result)) bool bookcopy_kit_good_net(bookcopy_kit *kit);
__attribute__((warn_unused_result)) bool bookcopy_kit_cut_both(bookcopy_kit *kit, uint32_t receiver_index, bool cut);
__attribute__((warn_unused_result)) bool bookcopy_kit_write_book(bookcopy_kit *kit, uint32_t host, const unsigned char *bytes, uint32_t size);
__attribute__((warn_unused_result)) bool bookcopy_kit_offer(bookcopy_kit *kit, uint32_t size, uint8_t seed, uint64_t number);
void bookcopy_kit_step(bookcopy_kit *kit);
__attribute__((warn_unused_result)) bool bookcopy_kit_half(bookcopy_kit *kit, uint32_t receiver_index);
__attribute__((warn_unused_result)) bool bookcopy_kit_revive(bookcopy_kit *kit, uint32_t receiver_index);
__attribute__((warn_unused_result)) ports_kfs_err_t bookcopy_kit_read(bookcopy_kit *kit, uint32_t host, const char *name, size_t *count);
__attribute__((warn_unused_result)) bool bookcopy_kit_same_bytes(const unsigned char *bytes, uint32_t size, uint8_t seed);
void bookcopy_kit_watch_digest(bookcopy_kit *kit, const uint8_t digest[BOOKCOPY_DIGEST_BYTES]);
__attribute__((warn_unused_result)) uint64_t bookcopy_kit_watched_parts(const bookcopy_kit *kit, uint32_t watch_index, uint16_t host);
void bookcopy_kit_reset_counts(bookcopy_kit *kit);

#endif

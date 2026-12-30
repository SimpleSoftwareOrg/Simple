#ifndef LIB_DRV_ROOTLOAD_SRC_ROOTLOAD_INTERNAL_H
#define LIB_DRV_ROOTLOAD_SRC_ROOTLOAD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

#include "lib/drv/rootanswer/rootanswer.h"
#include "lib/drv/rootload/rootload.h"
#include "lib/drv/rootswap/rootswap.h"
#include "lib/io/posix_own/posix_own.h"

typedef struct rootload_reader {
    uint32_t user;
    uint32_t owner;
    bool own_allowed;
} rootload_reader;

enum { ROOTLOAD_OTHERS_WRITE = S_IWGRP | S_IWOTH };

typedef struct rootload_way {
    uint32_t user;
    uint32_t owner;
    size_t judged;
} rootload_way;

typedef struct rootload_told {
    const char *what;
    const char *why;
} rootload_told;

typedef enum { ROOTLOAD_WAITS = 0, ROOTLOAD_LEAVES, ROOTLOAD_READS, ROOTLOAD_SEATS } rootload_work;
typedef enum { ROOTLOAD_ALONE = 0, ROOTLOAD_LEAVING, ROOTLOAD_SEARCHED, ROOTLOAD_STUCK } rootload_left;

enum { ROOTLOAD_LOOK_MS = 1000, ROOTLOAD_KEEP_MS = 60000, ROOTLOAD_TRIES = 2 };

typedef struct rootload_next {
    const rootload_host *host;
    rootload_place place;
    rootload files[ROOTLOAD_ROOMS];
    rootapp seats[ROOTLOAD_ROOMS];
    evhost_code codes[ROOTLOAD_ROOMS][EV_MAX_SYSTEMS];
    bool used[ROOTLOAD_ROOMS];
    uint8_t running;
    rootload_work work;
    rootload_left left;
    pown_search search;
    rootload seen;
    rootanswer answer;
    bool counted;
    bool uncounted;
    bool unwritten;
    bool just_exchanged;
    uint64_t keep_ms;
    uint64_t look_ms;
    char said[ROOTLOAD_SENTENCE_BYTES];
} rootload_next;

__attribute__((warn_unused_result)) rootapp_state rootload_seat(rootload_next *next, uint8_t which);
__attribute__((warn_unused_result)) rootapp_state rootload_seat_turn(rootload_next *next, uint8_t which);
__attribute__((warn_unused_result)) rootswap_port rootload_next_port(rootload_next *next);
void rootload_refuse(rootload_next *next, const char *sentence);
__attribute__((warn_unused_result)) uint8_t rootload_other(const rootload_next *next);
__attribute__((warn_unused_result)) const char *rootload_name_of(const rootload_next *next, uintptr_t place);
__attribute__((warn_unused_result)) rootload_left rootload_leave(rootload_next *next);
__attribute__((warn_unused_result)) bool rootload_leave_now(rootload_next *next);
__attribute__((warn_unused_result)) const char *rootload_first(rootload_next *next);
__attribute__((warn_unused_result)) bool rootload_instead(rootload_next *next);
__attribute__((warn_unused_result)) const char *rootload_answer_load(rootload_next *next, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootload_answer_is_open(const rootanswer *answer);
void rootload_try_load(rootload_next *next, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootload_try_begin(rootload_next *next, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootload_try_back(rootload_next *next, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootload_answer_keep(rootload_next *next, const ports_kfs_t *data);
void rootload_answered(rootload_next *next, rootanswer_state state, const char *sentence);
void rootload_serving(rootload_next *next, uint8_t which, const char *sentence);
__attribute__((warn_unused_result)) bool rootload_is_way_back(const rootload_next *next, const rootload *file);
void rootload_tell_refusal(const char *program, core_str_t before, const char *sentence);
void rootload_tell_loaded(const char *program, const rootload *load);
void rootload_tell_left(const char *program, const char *name, uintptr_t place);
__attribute__((warn_unused_result)) bool rootload_is_held(const struct stat *found, const rootload_reader *reader);
__attribute__((warn_unused_result)) bool rootload_held(int32_t file, int32_t folder, bool own_allowed);
__attribute__((warn_unused_result)) bool rootload_way_takes(rootload_way *way, const struct stat *found, bool last);
__attribute__((warn_unused_result)) int32_t rootload_walk(int32_t start, core_str_t path, rootload_way *way);
__attribute__((warn_unused_result)) uint32_t rootload_user(void);
__attribute__((warn_unused_result)) bool rootload_text(int32_t file, char *text, size_t *length);
void rootload_shut(int32_t file);
__attribute__((warn_unused_result)) bool rootload_say(rootload *load, rootload_told told);

#endif

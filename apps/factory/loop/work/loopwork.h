#ifndef APPS_FACTORY_LOOP_WORK_LOOPWORK_H
#define APPS_FACTORY_LOOP_WORK_LOOPWORK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/loop/book/loopbook.h"
#include "apps/factory/loop/book/looppick.h"
#include "apps/factory/loop/box/loopbox.h"
#include "apps/factory/loop/change/loopchange.h"
#include "apps/factory/loop/clean/loopclean.h"
#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/issue/loopconf.h"
#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/issue/loopissue.h"
#include "apps/factory/loop/read/loopevent.h"
#include "apps/factory/loop/read/loopread.h"
#include "lib/base/core/arena.h"

enum {
    LOOPWORK_LATER = 1024,
    LOOPWORK_WHY_BYTES = 1024,
    LOOPWORK_TROUBLE_BYTES = 4096,
    LOOPWORK_TEXT_BYTES = 65536,
    LOOPWORK_RUNS_BYTES = 262144,
    LOOPWORK_LIST_BYTES = 1048576,
    LOOPWORK_PATCH_BYTES = 1048576,
    LOOPWORK_LARGE_BYTES = 67108864,
    LOOPWORK_SMALL_BYTES = 8388608
};

typedef enum loopwork_store {
    LOOPWORK_CONF = 0,
    LOOPWORK_ORDER,
    LOOPWORK_EVENT,
    LOOPWORK_ISSUE,
    LOOPWORK_PULL,
    LOOPWORK_SMALL,
    LOOPWORK_STORES
} loopwork_store;

typedef struct loopwork_wait {
    int64_t issue;
    int64_t until;
    char why[LOOPWORK_WHY_BYTES];
} loopwork_wait;

typedef struct loopwork_clock {
    int64_t run;
    int64_t from_ms;
    int64_t last_ms;
} loopwork_clock;

typedef struct loopwork {
    const loopworld *world;
    loopconf conf;
    loopconf_order order;
    loopread_rows rows;
    loopread_view view;
    looppick_view state;
    looppick_list next;
    looppick_verdicts verdicts;
    ports_kfs_dirent_t said[LOOPPICK_VERDICTS];
    loopissue issue;
    loopissue_pulls pulls;
    loopissue_needs needs;
    loopissue_neighbour neighbour[LOOPBOOK_TICKETS];
    uint32_t neighbours;
    loopgithub_pull pull;
    loopevent event;
    loopcommand command;
    loopworld_answer answer;
    core_buf_t words;
    core_buf_t asks;
    bool held;
    bool seen;
    bool pulls_known;
    bool neighbours_known;
    bool unreadable;
    bool unclean;
    int64_t beaten_ms;
    int64_t last_ms[LOOPBOOK_TICKETS];
    int64_t looked_ms[LOOPBOOK_TICKETS];
    int64_t stuck_ms[LOOPBOOK_TICKETS];
    bool said_stuck[LOOPBOOK_TICKETS];
    loopwork_clock ended[LOOPBOOK_TICKETS];
    int64_t hangs;
    int64_t ask_closed_from;
    bool rested;
    bool quiet;
    int64_t unknown_neighbour;
    uint32_t unchecked;
    int64_t said_stays;
    loopwork_wait wait[LOOPWORK_LATER];
    core_arena_t arena[LOOPWORK_STORES];
    core_arena_t large;
    size_t patch_bytes;
    char digest[LOOPBOOK_ID_BYTES];
    char hold[LOOPWORK_WHY_BYTES];
    char trouble[LOOPWORK_WHY_BYTES];
    char why[LOOPWORK_TROUBLE_BYTES];
    char words_text[LOOPWORK_TROUBLE_BYTES];
    char asks_text[LOOPWORK_TROUBLE_BYTES];
    char troubles[LOOPWORK_TROUBLE_BYTES];
    char view_text[LOOPWORK_TEXT_BYTES];
    char runs_text[LOOPWORK_RUNS_BYTES];
    char line[LOOPWORK_LIST_BYTES];
    char patch[LOOPWORK_PATCH_BYTES];
    loopbox box;
    loopchange change;
    loopclean clean;
    loopbook book;
    _Alignas(64) unsigned char small[LOOPWORK_STORES][LOOPWORK_SMALL_BYTES];
    _Alignas(64) unsigned char big[LOOPWORK_LARGE_BYTES];
} loopwork;

bool loopwork_open(loopwork *work, const loopworld *world);
bool loopwork_read_settings(loopwork *work);
bool loopwork_read_journal(loopwork *work, bool repair);
void loopwork_round(loopwork *work);
bool loopwork_status(loopwork *work);

#endif

#ifndef APPS_FACTORY_LOOP_WORK_DESK_LOOPDESK_H
#define APPS_FACTORY_LOOP_WORK_DESK_LOOPDESK_H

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
    LOOPWORK_NEIGHBOURS = 2 * LOOPBOOK_TICKETS,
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

typedef enum loopwork_stage { LOOPWORK_GONE = 0, LOOPWORK_RUNS, LOOPWORK_SAID_NO, LOOPWORK_PATCH_WAITS, LOOPWORK_PULL_OPEN } loopwork_stage;

typedef struct loopwork_cause {
    int64_t issue;
    int64_t pull;
    int64_t run;
    loopwork_stage stage;
    uint64_t digest;
} loopwork_cause;

typedef struct loopwork_wait {
    int64_t issue;
    int64_t until;
    int64_t changed;
    loopwork_cause cause;
    char why[LOOPWORK_WHY_BYTES];
} loopwork_wait;

typedef struct loopwork_clock {
    int64_t run;
    int64_t from_ms;
    int64_t last_ms;
} loopwork_clock;

typedef struct loopwork_misses {
    int64_t run;
    int64_t from_ms;
    uint32_t asks;
} loopwork_misses;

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
    loopissue_neighbour neighbour[LOOPWORK_NEIGHBOURS];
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
    loopwork_misses missed[LOOPBOOK_TICKETS];
    int64_t stuck_ms[LOOPBOOK_TICKETS];
    bool said_stuck[LOOPBOOK_TICKETS];
    loopwork_clock ended[LOOPBOOK_TICKETS];
    int64_t hangs;
    int64_t ask_closed_from;
    bool rested;
    bool quiet;
    int64_t unknown_neighbour;
    bool unknown[LOOPBOOK_TICKETS];
    uint32_t unchecked;
    int64_t said_stays;
    uint32_t uncleared;
    int64_t said_uncleared[LOOPBOOK_TREES];
    int64_t for_person[LOOPBOOK_TICKETS];
    loopwork_cause cause;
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

typedef struct loopwork_wish {
    int64_t run;
    int64_t issue;
    int64_t minutes;
    int64_t project;
    core_str_t note;
} loopwork_wish;

void loopwork_note_trouble(loopwork *work, const char *step, core_str_t said);
__attribute__((warn_unused_result)) bool loopwork_fail(loopwork *work, const char *step, core_str_t said);
__attribute__((warn_unused_result)) bool loopwork_held(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_free(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_free_to_queue(loopwork *work);
void loopwork_note_hold(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_read_hold(loopwork *work);
__attribute__((warn_unused_result)) int64_t loopwork_now(const loopwork *work);
void loopwork_empty_arena(loopwork *work, loopwork_store store);
__attribute__((warn_unused_result)) core_arena_t *loopwork_arena(loopwork *work, loopwork_store store);
__attribute__((warn_unused_result)) bool loopwork_file(loopwork *work, const ports_kfs_t *files, const char *name, core_str_t *text);
__attribute__((warn_unused_result)) loopevent *loopwork_event(loopwork *work, loopevent_what what, const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) bool loopwork_tell(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_tell_plain(loopwork *work, loopevent_what what, const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) bool loopwork_aside(loopwork *work, const loopbook_ticket *ticket, core_str_t why, bool bad);
void loopwork_put_issue(core_buf_t *into, int64_t issue);
void loopwork_begin_words(loopwork *work, const char *words);
void loopwork_begin_plain(loopwork *work, const char *word);
void loopwork_begin_ask(loopwork *work, const char *word, const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) bool loopwork_ask(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_alive(loopwork *work, const char *state, core_str_t why);
__attribute__((warn_unused_result)) bool loopwork_factory(loopwork *work, const char *action, const loopwork_wish *wish);
__attribute__((warn_unused_result)) bool loopwork_look_at(loopwork *work, int64_t run);
__attribute__((warn_unused_result)) looprules_kind loopwork_ending(const loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_find_patch(loopwork *work);
__attribute__((warn_unused_result)) uint64_t loopwork_started(const loopwork *work);
void loopwork_github(loopwork *work, const char *words);
__attribute__((warn_unused_result)) bool loopwork_call(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_read_issue(loopwork *work, int64_t issue);
__attribute__((warn_unused_result)) bool loopwork_read_pulls(loopwork *work);
__attribute__((warn_unused_result)) loopwork_stage loopwork_stage_of(const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) loopwork_cause loopwork_cause_of_ticket(loopwork *work, int64_t issue);
__attribute__((warn_unused_result)) loopwork_cause loopwork_cause_of_pull(loopwork *work, const loopissue_pull *pull);
__attribute__((warn_unused_result)) bool loopwork_has_moved(loopwork *work, const loopwork_cause *cause);
__attribute__((warn_unused_result)) bool loopwork_is_unknown(loopwork *work, loopwork_cause *cause);
__attribute__((warn_unused_result)) bool loopwork_is_listed(const loopwork *work, const loopbook_ticket *ticket);
void loopwork_compare_pulls(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_read_pull(loopwork *work, int64_t pull);
__attribute__((warn_unused_result)) bool loopwork_mark(loopwork *work, loopbook_ticket *ticket, bool marked);
__attribute__((warn_unused_result)) bool loopwork_may_land(loopwork *work);
void loopwork_beat(loopwork *work, core_str_t why);

#endif

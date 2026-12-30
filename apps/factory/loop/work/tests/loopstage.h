#ifndef APPS_FACTORY_LOOP_WORK_TESTS_LOOPSTAGE_H
#define APPS_FACTORY_LOOP_WORK_TESTS_LOOPSTAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "lib/sim/simfs/simfs.h"

enum {
    LOOPSTAGE_RUNS = 8,
    LOOPSTAGE_FILES = 32,
    LOOPSTAGE_FILE_BYTES = 262144,
    LOOPSTAGE_STORAGE = LOOPSTAGE_FILES * 512 + LOOPSTAGE_FILE_BYTES + 4096,
    LOOPSTAGE_TEXT = 65536,
    LOOPSTAGE_NOTE = 8192,
    LOOPSTAGE_LIST = 64,
    LOOPSTAGE_NAMED = 12,
    LOOPSTAGE_FIRST_RUN = 20,
    LOOPSTAGE_ISSUE = 7
};

typedef enum loopstage_state {
    LOOPSTAGE_RUNNING = 0,
    LOOPSTAGE_READY,
    LOOPSTAGE_PUBLISHING,
    LOOPSTAGE_PUBLISHED,
    LOOPSTAGE_ENDED,
    LOOPSTAGE_GONE
} loopstage_state;

typedef struct loopstage_files {
    simfs_t files;
    _Alignas(16) unsigned char storage[LOOPSTAGE_STORAGE];
} loopstage_files;

typedef struct loopstage_run {
    int64_t run;
    int64_t issue;
    loopstage_state state;
    bool merged;
    bool closed;
    bool queued;
    bool moved;
    bool tree;
    int64_t project;
} loopstage_run;

typedef struct loopstage_counts {
    uint32_t starts;
    uint32_t publishes;
    uint32_t queues;
    uint32_t marks;
    uint32_t closes;
    uint32_t clears;
    uint32_t left;
    uint32_t clashes;
    uint32_t discards;
    uint32_t looks;
    uint32_t checks;
    uint32_t bases;
    uint32_t drops;
    uint32_t asks;
    uint32_t agains;
    uint32_t leaves;
    uint32_t logs;
    uint32_t tells;
    uint32_t reruns;
    uint32_t questions;
    uint32_t pull_lists;
} loopstage_counts;

typedef struct loopstage {
    loopworld world;
    loopstage_files home;
    loopstage_files blobs;
    loopstage_files readings[LOOPSTAGE_RUNS];
    loopstage_run run[LOOPSTAGE_RUNS];
    loopstage_counts counts;
    uint32_t runs;
    uint32_t steps;
    uint32_t dies_at;
    uint32_t places;
    int64_t now;
    int32_t guard_code;
    const char *end_state;
    const char *issue_body;
    const char *first_body;
    const char *issue_comments;
    const char *note;
    const char *local;
    const char *deploy;
    char guard_list[LOOPSTAGE_LIST];
    bool marked;
    bool issue_closed;
    char closed_issue[LOOPSTAGE_LIST];
    bool red;
    bool conflicts;
    bool base_red;
    uint32_t reds;
    uint32_t others;
    bool close_refused;
    bool queue_waits;
    const char *log;
    const char *again_refused;
    bool stop_refused;
    const char *left;
    bool mounted;
    bool refuses;
    bool loses_publish;
    bool base_has_no_list;
    bool too_long;
    bool never_ends;
    bool deploy_breaks;
    bool keeps_runs;
    bool discard_fails;
    bool base_has_no_check;
    bool check_refused;
    bool patch_is_lost;
    bool memory_is_short;
    const char *strange_box;
    uint32_t stays_created;
    uint32_t start_seconds;
    int64_t docker_ms;
    char boxes[LOOPSTAGE_NOTE];
    const char *check_box;
    const char *check_said;
    const char *base_box;
    const char *base_said;
    bool drop_refused;
    bool list_refused;
    bool tree_is_shut;
    bool tree_stays;
    int64_t clearing;
    uint32_t clears_for;
    uint32_t clear_until;
    int64_t cannot_clear;
    uint32_t lists;
    char did[LOOPSTAGE_TEXT];
    int32_t look_code;
    int32_t entry_code;
    uint32_t no_at_open;
    const char *late_digest;
    int64_t disk_gb;
    int64_t discarded;
    const char *breaks_only;
    const char *lost_issue;
    const char *pulls;
    bool silent;
    const char *refused;
    int32_t factory_code;
    ports_kfs_t opened;
    const char *order_in_round;
    char said[LOOPSTAGE_TEXT];
    char check_command[LOOPSTAGE_TEXT];
    char base_command[LOOPSTAGE_TEXT];
    char look_command[LOOPSTAGE_TEXT];
    char out[LOOPSTAGE_TEXT];
} loopstage;

void loopstage_init(loopstage *stage);
void loopstage_add_settings(loopstage *stage, const char *settings);
void loopstage_take_two(loopstage *stage);
void loopstage_put(loopstage *stage, const char *name, const char *text);
void loopstage_say(loopstage *stage, int64_t run, const char *digest, const char *word);
typedef struct loopstage_verdict {
    const char *digest;
    const char *word;
    const char *reader;
} loopstage_verdict;

void loopstage_answer(loopstage *stage, const char *file, const loopstage_verdict *said);
void loopstage_answer_for(loopstage *stage, int64_t run, const char *file, const loopstage_verdict *said);
__attribute__((warn_unused_result)) bool loopstage_step(loopstage *stage);
__attribute__((warn_unused_result)) bool loopstage_is_dead(loopstage *stage);
void loopstage_die_in_write(loopstage *stage, uint64_t write);
__attribute__((warn_unused_result)) bool loopstage_revive(loopstage *stage);
__attribute__((warn_unused_result)) bool loopstage_did(const loopstage *stage, const char *steps);
__attribute__((warn_unused_result)) loopstage_run *loopstage_find(loopstage *stage, int64_t run);
void loopstage_keep_patch(loopstage *stage, const char *patch, char digest[65]);
void loopstage_patch_of(int64_t run, core_buf_t *into);
__attribute__((warn_unused_result)) const char *loopstage_new_box(loopstage *stage, loopworld_answer *answer);
__attribute__((warn_unused_result)) core_str_t loopstage_say_box(loopstage *stage, const char *box, const char *command);
__attribute__((warn_unused_result)) bool loopstage_factory(loopstage *stage, const loopcommand *command, loopworld_answer *answer);
__attribute__((warn_unused_result)) bool loopstage_github(loopstage *stage, const loopcommand *command, loopworld_answer *answer);

#endif

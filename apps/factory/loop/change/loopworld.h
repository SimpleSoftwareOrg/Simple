#ifndef APPS_FACTORY_LOOP_CHANGE_LOOPWORLD_H
#define APPS_FACTORY_LOOP_CHANGE_LOOPWORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

enum { LOOPCOMMAND_WORDS = 40, LOOPCOMMAND_SETTINGS = 12, LOOPCOMMAND_TEXT_BYTES = 65536 };

typedef struct loopcommand {
    char *word[LOOPCOMMAND_WORDS + 1];
    char *setting[LOOPCOMMAND_SETTINGS + 1];
    core_str_t input;
    size_t used;
    uint32_t words;
    uint32_t settings;
    uint32_t seconds;
    bool fits;
    char text[LOOPCOMMAND_TEXT_BYTES];
} loopcommand;

typedef struct loopworld_answer {
    int32_t code;
    bool cut;
    core_str_t out;
    core_str_t err;
} loopworld_answer;

typedef struct loopworld_room {
    int64_t disk_gb;
    int64_t memory_gb;
} loopworld_room;

typedef enum loopworld_tree {
    LOOPWORLD_NOTHING = 0,
    LOOPWORLD_REFUSED,
    LOOPWORLD_PLAIN,
    LOOPWORLD_USED,
    LOOPWORLD_TAKEN,
    LOOPWORLD_BROKEN,
    LOOPWORLD_GOES
} loopworld_tree;

typedef struct loopworld_output {
    core_str_t runs;
    int64_t run;
} loopworld_output;

typedef struct loopworld_ops {
    bool (*run)(void *context, const loopcommand *command, loopworld_answer *answer);
    int64_t (*now_ms)(void *context);
    bool (*local)(void *context, const char *form, core_buf_t *into);
    bool (*room)(void *context, core_str_t disk, loopworld_room *room);
    bool (*read)(void *context, core_str_t path, core_buf_t *into);
    bool (*lay)(void *context, core_str_t path, core_str_t bytes);
    bool (*make)(void *context, core_str_t path);
    bool (*open)(void *context, core_str_t path, ports_kfs_t *files);
    bool (*move)(void *context, const char *from, const char *into);
    bool (*real)(void *context, core_str_t path, core_buf_t *into);
    loopworld_tree (*look)(void *context, const loopworld_output *output);
    loopworld_tree (*clear)(void *context, const loopworld_output *output, uint64_t *bytes);
    void (*leave)(void *context);
    bool (*say)(void *context, core_str_t text);
    bool (*rest)(void *context, int64_t milliseconds);
} loopworld_ops;

typedef struct loopworld {
    const loopworld_ops *ops;
    void *context;
    ports_kfs_t home;
    core_str_t home_path;
    core_str_t search_path;
    int64_t process;
} loopworld;

void loopcommand_begin(loopcommand *command, core_str_t program, uint32_t seconds);
void loopcommand_add(loopcommand *command, core_str_t word);
void loopcommand_add_words(loopcommand *command, const char *words);
void loopcommand_add_pair(loopcommand *command, core_str_t head, core_str_t tail);
void loopcommand_add_number(loopcommand *command, const char *head, int64_t number);
void loopcommand_set(loopcommand *command, const char *name, core_str_t value);
__attribute__((warn_unused_result)) bool loopcommand_run(const loopworld *world, const loopcommand *command, loopworld_answer *answer);

#endif

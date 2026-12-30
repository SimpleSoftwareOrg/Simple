#ifndef APPS_FACTORY_CLONE_ROWS_CLONE_ROWS_H
#define APPS_FACTORY_CLONE_ROWS_CLONE_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CLONE_ROWS_STEPS = 9,
    CLONE_ROWS_PIECES_MAX = 26,
    CLONE_ROWS_TEXT_BYTES = 1024,
    CLONE_ROWS_PATH_MAX = 256,
    CLONE_ROWS_REPOSITORY_MAX = 140,
    CLONE_ROWS_ENV_COUNT = 5,
    CLONE_ROWS_PIECE_RESERVED = 7
};

typedef enum clone_rows_step {
    CLONE_ROWS_COPY = 0,
    CLONE_ROWS_SPARSE = 1,
    CLONE_ROWS_SWITCH = 2,
    CLONE_ROWS_UNREMOTE = 3,
    CLONE_ROWS_BASE = 4,
    CLONE_ROWS_SIZE = 5,
    CLONE_ROWS_GATE = 6,
    CLONE_ROWS_APPLY = 7,
    CLONE_ROWS_DIFF = 8
} clone_rows_step;

typedef enum clone_rows_slot { CLONE_ROWS_FIXED = 0, CLONE_ROWS_REVISION = 1, CLONE_ROWS_HASH = 2 } clone_rows_slot;

typedef struct clone_rows_spec {
    const char *git;
    const char *usage;
    const char *mirror;
    const char *hooks;
    const char *gate;
    const char *blobs;
} clone_rows_spec;

typedef struct clone_rows_piece {
    const char *text;
    uint8_t slot;
    uint8_t reserved[CLONE_ROWS_PIECE_RESERVED];
} clone_rows_piece;

typedef struct clone_rows_list {
    uint32_t count;
    size_t used;
    clone_rows_piece pieces[CLONE_ROWS_PIECES_MAX];
    char text[CLONE_ROWS_TEXT_BYTES];
} clone_rows_list;

extern const char *const clone_rows_programs[CLONE_ROWS_STEPS];
extern const char *const clone_rows_environment[CLONE_ROWS_ENV_COUNT];

__attribute__((warn_unused_result)) bool clone_rows_path_ok(const char *path);
__attribute__((warn_unused_result)) bool clone_rows_repository_ok(const char *repository);
__attribute__((warn_unused_result)) bool clone_rows_spec_ok(const clone_rows_spec *spec);
__attribute__((warn_unused_result)) bool clone_rows_build(const clone_rows_spec *spec, uint8_t step, clone_rows_list *list);

#endif

#ifndef APPS_FACTORY_CONTAINER_CONTAINER_H
#define APPS_FACTORY_CONTAINER_CONTAINER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { CONTAINER_FIRST_PLACE = 1, CONTAINER_SECOND_PLACE = 2, CONTAINER_LAST_PLACE = 4, CONTAINER_BESIDE = 3 };

enum {
    CONTAINER_MOUNTS_MAX = 7,
    CONTAINER_WORDS_MAX = 5,
    CONTAINER_PIECES_MAX = 32,
    CONTAINER_TEXT_BYTES = 4096,
    CONTAINER_PATH_MAX = 256,
    CONTAINER_WORD_MAX = 256,
    CONTAINER_IMAGE_MAX = 256,
    CONTAINER_PREFIX_MAX = 32,
    CONTAINER_DIGEST_HEX = 64,
    CONTAINER_DIGITS_MAX = 20,
    CONTAINER_MEMORY_MIN = 6291456,
    CONTAINER_CPU_MILLIS_MAX = 1024000,
    CONTAINER_PIDS_MAX = 4194304,
    CONTAINER_PROBE_BYTES = CONTAINER_TEXT_BYTES + CONTAINER_PIECES_MAX * CONTAINER_DIGITS_MAX
};

typedef enum { CONTAINER_FIXED = 0, CONTAINER_RUN_ID, CONTAINER_VALUE } container_slot;

typedef struct container_mount {
    const char *source;
    const char *target;
    bool per_run;
    bool read_only;
} container_mount;

typedef struct container_spec {
    const char *docker;
    const char *prefix;
    const char *image;
    const char *env_file;
    const char *const *command;
    const container_mount *mounts;
    uint64_t memory_bytes;
    uint32_t command_count;
    uint32_t mount_count;
    uint32_t cpu_millis;
    uint32_t pids;
    bool offline;
    uint8_t place;
} container_spec;

typedef struct container_piece {
    const char *prefix;
    const char *suffix;
    uint8_t slot;
} container_piece;

typedef struct container_list {
    uint32_t count;
    size_t used;
    container_piece pieces[CONTAINER_PIECES_MAX];
    char text[CONTAINER_TEXT_BYTES];
    char probe[CONTAINER_PROBE_BYTES];
} container_list;

typedef struct container_fill {
    uint64_t run_id;
    uint64_t value;
} container_fill;

extern const char container_run_program[];
extern const char container_kill_program[];

__attribute__((warn_unused_result)) const char *container_program_of(uint8_t place);
__attribute__((warn_unused_result)) bool container_spec_ok(const container_spec *spec);
__attribute__((warn_unused_result)) size_t container_decimal(uint64_t value, char *out);
__attribute__((warn_unused_result)) bool container_run_list(const container_spec *spec, container_list *list);
__attribute__((warn_unused_result)) bool container_harvest_list(const container_spec *spec, container_list *list);
__attribute__((warn_unused_result)) bool container_kill_list(const container_spec *spec, container_list *list);
__attribute__((warn_unused_result)) size_t container_render(const container_list *list, container_fill fill, char *bytes, size_t cap);

#endif

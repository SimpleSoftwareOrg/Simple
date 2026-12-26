#ifndef TOOLS_LAKE_FARMMAKE_FARMMAKE_H
#define TOOLS_LAKE_FARMMAKE_FARMMAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FARMMAKE_MACHINES = 24, FARMMAKE_CLASSES = 64, FARMMAKE_JOBS = 65536, FARMMAKE_KINDS = 8, FARMMAKE_LINE_BYTES = 256 };

typedef enum {
    FARMMAKE_RUN = 0,
    FARMMAKE_THREADS,
    FARMMAKE_MEMORY,
    FARMMAKE_SPACE,
    FARMMAKE_DISK,
    FARMMAKE_NETWORK,
    FARMMAKE_DRAWN
} farmmake_figure;

typedef enum { FARMMAKE_MACHINE_FILE = 0, FARMMAKE_CLASS_FILE, FARMMAKE_JOB_FILE } farmmake_file;

typedef struct farmmake_request {
    uint64_t seed;
    farmmake_file file;
    uint32_t machines;
    uint32_t classes;
    uint32_t jobs;
    uint32_t left_out_percent;
} farmmake_request;

typedef struct farmmake_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} farmmake_out;

typedef struct farmmake_kind {
    uint32_t figures[FARMMAKE_DRAWN];
} farmmake_kind;

typedef struct farmmake {
    const farmmake_out *out;
    farmmake_kind kinds[FARMMAKE_CLASSES][FARMMAKE_KINDS];
    char line[FARMMAKE_LINE_BYTES];
} farmmake;

bool farmmake_request_of(int count, char *const *arguments, farmmake_request *request);
bool farmmake_write(farmmake *work, const farmmake_request *request, const farmmake_out *out);

#endif

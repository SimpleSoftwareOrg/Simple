#ifndef LIB_SIM_UILINE_UILINE_H
#define LIB_SIM_UILINE_UILINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_unix/posix_unix.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"

enum { UILINE_CONNS = 4, UILINE_SOCKS = 4, UILINE_FILES = 8, UILINE_RING_BYTES = 131072 };

enum { UILINE_FIRST_SOCK = 3, UILINE_FIRST_CONN = 16 };

typedef enum uiline_rc {
    UILINE_OK = 0,
    UILINE_NONE,
    UILINE_FULL,
    UILINE_REFUSED,
    UILINE_ENDED,
    UILINE_STOPPED,
    UILINE_SMALL,
    UILINE_ENDLESS,
    UILINE_ARG
} uiline_rc;

typedef struct uiline_ring {
    uint32_t start;
    uint32_t len;
    unsigned char bytes[UILINE_RING_BYTES];
} uiline_ring;

typedef struct uiline_conn {
    uint64_t person;
    uint32_t sock;
    bool accepted;
    bool left;
    bool reset;
    bool ended;
    bool stopped;
    uiline_ring said;
    uiline_ring told;
} uiline_conn;

typedef struct uiline_sock {
    bool used;
    bool listening;
} uiline_sock;

typedef enum uiline_kind { UILINE_NO_FILE = 0, UILINE_DIR, UILINE_SOCKET } uiline_kind;

typedef struct uiline_file {
    uiline_kind kind;
    uint32_t mode;
    uint32_t sock;
    char path[PUNIX_PATH_MAX + 1u];
} uiline_file;

typedef struct uiline {
    simclock_t *clock;
    simrng_t random;
    uint64_t persons;
    bool cuts;
    uiline_sock socks[UILINE_SOCKS];
    uiline_file files[UILINE_FILES];
    uiline_conn conns[UILINE_CONNS];
} uiline;

typedef struct uiline_text {
    char *bytes;
    uint32_t cap;
    uint32_t len;
} uiline_text;

typedef struct uiline_facts {
    uint32_t unread_by_program;
    uint32_t unread_by_person;
    bool accepted;
    bool ended;
    bool stopped;
} uiline_facts;

__attribute__((warn_unused_result)) bool uiline_init(uiline *line, simclock_t *clock, uint64_t seed);
__attribute__((warn_unused_result)) const punix_sys_t *uiline_table(void);
void uiline_crash(uiline *line);

__attribute__((warn_unused_result)) uiline_rc uiline_connect(uiline *line, const char *path, uint64_t *person);
__attribute__((warn_unused_result)) uiline_rc uiline_write(uiline *line, uint64_t person, const void *bytes, uint32_t len);
__attribute__((warn_unused_result)) uiline_rc uiline_take(uiline *line, uint64_t person, uiline_text *text);
__attribute__((warn_unused_result)) uiline_rc uiline_stop(uiline *line, uint64_t person, bool stopped);
__attribute__((warn_unused_result)) uiline_rc uiline_close(uiline *line, uint64_t person);
__attribute__((warn_unused_result)) uiline_rc uiline_reset(uiline *line, uint64_t person);

__attribute__((warn_unused_result)) uint32_t uiline_open(const uiline *line);
__attribute__((warn_unused_result)) bool uiline_facts_of(const uiline *line, uint64_t person, uiline_facts *facts);
__attribute__((warn_unused_result)) const uiline_file *uiline_file_of(const uiline *line, const char *path);

#endif

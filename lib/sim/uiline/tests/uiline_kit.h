#ifndef LIB_SIM_UILINE_TESTS_UILINE_KIT_H
#define LIB_SIM_UILINE_TESTS_UILINE_KIT_H

#include "lib/sim/uiline/uiline.h"

enum { UILINEKIT_START_MS = 1000, UILINEKIT_CONNS = 6, UILINEKIT_LINE = 128 };

typedef struct uilinekit_server {
    punix_t listener;
    int32_t handles[UILINEKIT_CONNS];
    int32_t wait_handles[UILINEKIT_CONNS + 1];
} uilinekit_server;

extern uiline uilinekit_line;
extern simclock_t uilinekit_clock;
extern uilinekit_server uilinekit_program;
extern const char uilinekit_path[];

__attribute__((warn_unused_result)) bool uilinekit_open(uint64_t seed);
__attribute__((warn_unused_result)) punix_rc_t uilinekit_listen(uilinekit_server *server);
__attribute__((warn_unused_result)) uint64_t uilinekit_come(uint32_t *conn);
__attribute__((warn_unused_result)) uiline_rc uilinekit_say(uint64_t person, const char *line);
__attribute__((warn_unused_result)) size_t uilinekit_hear(uint32_t conn, void *bytes, size_t cap);
__attribute__((warn_unused_result)) size_t uilinekit_tell(uint32_t conn, const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool uilinekit_reads(uint64_t person, const char *line);

#endif

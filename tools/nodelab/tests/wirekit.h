#ifndef TOOLS_NODELAB_TESTS_WIREKIT_H
#define TOOLS_NODELAB_TESTS_WIREKIT_H

#include "ctest/ctest.h"
#include "tools/nodelab/wireloop.h"

typedef struct wirekit {
    wireloop wire;
    uint64_t now;
    int32_t head;
    char folder[512];
    char log[8192];
} wirekit;

extern wirekit kit;

void kit_enter(ctest_t *test);
void kit_leave(ctest_t *test);
void kit_start(ctest_t *test);
void kit_stop(ctest_t *test);
void kit_listen(ctest_t *test, int32_t backlog);
void kit_rules(ctest_t *test, const char *text);
void kit_turns(ctest_t *test);
int32_t kit_dial(ctest_t *test, uint32_t node, uint16_t port);
int32_t kit_accept(ctest_t *test);
uint32_t kit_give(int32_t into, const char *bytes, uint32_t len);
uint32_t kit_take(int32_t from, char *bytes, uint32_t len);
bool kit_ended(int32_t from);
bool kit_logged(const char *text);

#endif

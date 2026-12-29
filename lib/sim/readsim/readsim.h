#ifndef LIB_SIM_READSIM_READSIM_H
#define LIB_SIM_READSIM_READSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/qmp/qmp_io.h"

enum {
    READSIM_INBOUND_CAP = 262144,
    READSIM_SENT_CAP = 4096,
    READSIM_DESCRIPTOR = 7
};

typedef struct readsim {
    char inbound[READSIM_INBOUND_CAP];
    size_t inbound_len;
    size_t inbound_taken;
    char sent[READSIM_SENT_CAP];
    size_t sent_len;
    size_t recv_chunk;
    size_t send_chunk;
    uint32_t connects;
    uint32_t closes;
    bool open;
    bool refuses;
    bool hung_up;
} readsim;

void readsim_reset(readsim *sim);
__attribute__((warn_unused_result)) qmp_sys readsim_sys(void);
__attribute__((warn_unused_result)) bool readsim_say(readsim *sim, const char *bytes, size_t len);
__attribute__((warn_unused_result)) bool readsim_say_text(readsim *sim, const char *text);
void readsim_hang_up(readsim *sim);
__attribute__((warn_unused_result)) uint32_t readsim_asked(const readsim *sim, uint32_t *number);
__attribute__((warn_unused_result)) const char *readsim_last_question(const readsim *sim);

#endif

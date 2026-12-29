#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_VIBER_APP_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_VIBER_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/hostsim.h"

enum {
    POSTING_VIBER_APP_POSTING = 0,
    POSTING_VIBER_APP_VENUE = 1,
    POSTING_VIBER_APP_FRONT = 2,
    POSTING_VIBER_APP_INBOX = 3,
    POSTING_VIBER_APP_HEADERS = 4
};

typedef struct posting_viber_seen {
    uint32_t calls;
    uint32_t header_count;
    size_t method_len;
    size_t host_len;
    size_t path_len;
    size_t body_len;
    size_t header_name_len[POSTING_VIBER_APP_HEADERS];
    size_t header_value_len[POSTING_VIBER_APP_HEADERS];
    char method[16];
    char host[64];
    char path[64];
    char body[4096];
    char header_name[POSTING_VIBER_APP_HEADERS][64];
    char header_value[POSTING_VIBER_APP_HEADERS][128];
} posting_viber_seen;

__attribute__((warn_unused_result)) const char *posting_viber_app_token(void);
__attribute__((warn_unused_result)) bool posting_viber_app_boot(void);
__attribute__((warn_unused_result)) bool posting_viber_app_restart(void);
__attribute__((warn_unused_result)) int32_t posting_viber_app_stop(void);
__attribute__((warn_unused_result)) int32_t posting_viber_app_run(uint64_t millis);
__attribute__((warn_unused_result)) bool posting_viber_app_push(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool posting_viber_app_push_venue(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) hostsim *posting_viber_app_host(void);
__attribute__((warn_unused_result)) const posting_viber_seen *posting_viber_app_seen(void);
void posting_viber_app_seen_reset(void);
void posting_viber_app_answer(uint16_t status, const char *body);

#endif

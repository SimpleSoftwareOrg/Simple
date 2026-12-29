#ifndef LIB_SIM_HOSTSIM_TESTS_VAULT_H
#define LIB_SIM_HOSTSIM_TESTS_VAULT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootkeypage.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { VAULT_SYSTEM = 1, VAULT_CHANGED = EV_SCOPE_KINDS + 0, VAULT_PAGE = EV_SCOPE_KINDS + 1, VAULT_ADDRESS_BYTES = 256 };

typedef struct vault_changed {
    int64_t at_utc;
    uint32_t change;
    uint32_t person;
    uint32_t number;
    uint32_t action;
} vault_changed;

typedef struct vault_page {
    uint16_t address_bytes;
    uint8_t reserved[6];
} vault_page;

typedef struct vault_state {
    uint32_t change;
    uint32_t changes;
    uint32_t pages;
    uint32_t address_len;
    char address[VAULT_ADDRESS_BYTES];
} vault_state;

extern vault_state vault_book;
extern root_key_page vault_plan;
extern const char vault_lines[];

__attribute__((warn_unused_result)) bool vault_ready(const char *lines);
__attribute__((warn_unused_result)) bool vault_put(const char *name, const char *text);
__attribute__((warn_unused_result)) bool vault_has(const char *name);
__attribute__((warn_unused_result)) bool vault_drop(const char *name);
__attribute__((warn_unused_result)) bool vault_silent(void);
__attribute__((warn_unused_result)) bool vault_started(void);
__attribute__((warn_unused_result)) bool vault_connector_answers(void);
__attribute__((warn_unused_result)) uint32_t vault_request(const char *start, const char *token_name, core_str_t body);
__attribute__((warn_unused_result)) uint16_t vault_status(uint32_t client);
__attribute__((warn_unused_result)) uint16_t vault_get(const char *path, const char *token_name);
__attribute__((warn_unused_result)) bool vault_run_read(char *run, size_t capacity);

#endif

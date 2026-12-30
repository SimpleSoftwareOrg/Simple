#ifndef LIB_SIM_HOSTSIM_TESTS_PAGESTAND_H
#define LIB_SIM_HOSTSIM_TESTS_PAGESTAND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/sim/hostsim/tests/vault.h"

enum { PAGESTAND_LINE_BYTES = 256 };

typedef struct pagestand_seen {
    uint32_t told;
    uint32_t asked_owner;
    uint32_t steps;
    uint32_t received_at_open;
    uint16_t port_at_open;
    uint16_t keys_port_at_open;
    bool owned;
    bool memory_given;
    size_t link_count;
    char links[ROOT_PAGE_LINKS][PAGESTAND_LINE_BYTES];
    char note[PAGESTAND_LINE_BYTES];
} pagestand_seen;

extern pagestand_seen pagestand_book;
extern root_club_page pagestand_page;
extern const char pagestand_lines[];

__attribute__((warn_unused_result)) bool pagestand_ready(const char *lines);
__attribute__((warn_unused_result)) bool pagestand_started(const char *lines);
__attribute__((warn_unused_result)) uint32_t pagestand_request(const char *target, const char *token_name);
__attribute__((warn_unused_result)) uint16_t pagestand_get(const char *target, const char *token_name);
__attribute__((warn_unused_result)) uint32_t pagestand_errors(void);

#endif

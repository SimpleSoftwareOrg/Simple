#ifndef LIB_MOD_NODEWORK_NODEPLACE_NODEPLACE_H
#define LIB_MOD_NODEWORK_NODEPLACE_NODEPLACE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { NODEPLACE_MOST = 32 };

enum { NODEPLACE_FIRST_FIT = 1 };

enum { NODEPLACE_CHOSEN = 0, NODEPLACE_NO_OPEN_NODE = 1, NODEPLACE_NO_ROOM = 2 };

typedef struct nodeplace_setup {
    uint32_t rule;
    uint32_t cluster;
} nodeplace_setup;

typedef struct nodeplace_arrival {
    uint64_t job;
    int64_t time_us;
} nodeplace_arrival;

typedef struct nodeplace_arrivals {
    nodeplace_arrival rows[NODEBOOK_JOBS];
} nodeplace_arrivals;

typedef struct nodeplace_state {
    nodeplace_setup setup;
    nodeplace_arrivals arrivals;
} nodeplace_state;

typedef struct nodeplace_node {
    nodework_demand size;
    nodework_demand room;
    uint32_t open_tries;
    uint32_t places;
    uint8_t health;
    bool open;
    uint8_t reserved[6];
} nodeplace_node;

typedef struct nodeplace_question {
    const nodeplace_node *nodes;
    uint16_t node_count;
    uint64_t waited_ms;
    nodework_demand demand;
} nodeplace_question;

typedef struct nodeplace_answer {
    uint64_t job;
    uint16_t node;
    uint8_t reason;
    uint8_t reserved[5];
} nodeplace_answer;

typedef nodeplace_answer (*nodeplace_rule)(const nodeplace_question *question);

typedef struct nodeplace_request {
    const nodebook_state *book;
    const nodeplace_arrivals *arrivals;
    nodeplace_node *nodes;
    nodeplace_rule rule;
    int64_t now_us;
} nodeplace_request;

bool nodeplace_fits(const nodeplace_node *node, const nodework_demand *demand);
nodeplace_answer nodeplace_first_fit(const nodeplace_question *question);
uint32_t nodeplace_choose(const nodeplace_request *request, nodeplace_answer *answers);

extern const ev_module nodeplace_module;

#endif

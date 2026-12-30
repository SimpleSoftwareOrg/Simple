#ifndef LIB_MOD_SWITCHES_TESTS_SWITCHES_CLOSED_H
#define LIB_MOD_SWITCHES_TESTS_SWITCHES_CLOSED_H

#include <stdint.h>

#include "lib/mod/switches/catalog/switches_book.h"

typedef enum switches_proof {
    SWITCHES_CLOSED_PROVEN = 0,
    SWITCHES_CLOSED_UNKNOWN_NAME,
    SWITCHES_CLOSED_STARTS_ON,
    SWITCHES_CLOSED_NO_EXAMPLE,
    SWITCHES_CLOSED_DIFFERS
} switches_proof;

typedef struct switches_example {
    const void *asked;
    const void *answer;
    uint32_t asked_bytes;
    uint32_t answer_bytes;
} switches_example;

typedef struct switches_examples {
    const switches_example *list;
    uint32_t count;
} switches_examples;

typedef struct switches_app switches_app;

struct switches_app {
    uint32_t (*run)(const switches_app *app, const switches_example *example);
    switches_book *book;
    unsigned char *answer;
    uint32_t room;
    void *context;
};

typedef struct switches_difference {
    uint32_t example;
    uint32_t byte;
} switches_difference;

__attribute__((warn_unused_result)) switches_proof switches_closed(const switches_app *app, core_str_t name, const switches_examples *examples,
                                                                   switches_difference *difference);

#endif

#ifndef LIB_SIM_LANDLINE_LANDLINE_WORLD_H
#define LIB_SIM_LANDLINE_LANDLINE_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/sim/landline/landline_app.h"
#include "lib/sim/landline/landline_notes.h"

enum { ORDER_WORLD_TEXT_BYTES = 65536, ORDER_WORLD_ID_BYTES = 20 };

typedef struct order_world_text {
    char bytes[ORDER_WORLD_TEXT_BYTES];
    uint32_t length;
} order_world_text;

typedef struct order_world_end {
    order_world_text output;
    uint32_t after_s;
    int32_t exit_code;
    bool lost;
} order_world_end;

typedef struct order_world_built {
    order_world_text answer;
    uint32_t after_s;
    bool silent;
} order_world_built;

typedef struct order_world_started {
    core_str_t program;
    core_str_t order;
    const uint8_t *digest;
} order_world_started;

typedef struct order_world_asked {
    landing_asked event;
    core_str_t question;
} order_world_asked;

typedef struct order_world_ops {
    void (*run)(void *context, const order_world_started *started, order_world_end *end);
    void (*build)(void *context, const order_world_asked *asked, order_world_built *built);
} order_world_ops;

typedef struct order_world_port {
    void *context;
    const order_world_ops *ops;
} order_world_port;

typedef struct order_world_settings {
    order_projects order;
    hands_projects hands;
} order_world_settings;

__attribute__((warn_unused_result)) bool order_world_open(const order_world_port *port, const order_world_settings *settings);
__attribute__((warn_unused_result)) bool order_world_open_again(void);
void order_world_restart_at(uint32_t push);
__attribute__((warn_unused_result)) uint32_t order_world_pushes(void);
__attribute__((warn_unused_result)) bool order_world_push(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool order_world_pass(uint32_t seconds);
__attribute__((warn_unused_result)) bool order_world_is_quiet(void);
__attribute__((warn_unused_result)) uint32_t order_world_now_s(void);
__attribute__((warn_unused_result)) const intake_book *order_world_intake(void);
__attribute__((warn_unused_result)) const hands_book *order_world_hands(void);
__attribute__((warn_unused_result)) const order_book *order_world_order(void);
__attribute__((warn_unused_result)) uint32_t order_world_refused(void);

__attribute__((warn_unused_result)) bool order_world_first(uint32_t project, const uint8_t *commit, const uint8_t *tree);
__attribute__((warn_unused_result)) bool order_world_offer(uint32_t word, uint32_t project, const uint8_t *commit);
__attribute__((warn_unused_result)) bool order_world_agree(uint32_t change, uint64_t run);
__attribute__((warn_unused_result)) bool order_world_wish(uint8_t what, uint8_t reason);
__attribute__((warn_unused_result)) bool order_world_take_out(uint32_t change);

#endif

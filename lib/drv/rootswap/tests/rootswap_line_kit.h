#ifndef LIB_DRV_ROOTSWAP_TESTS_ROOTSWAP_LINE_KIT_H
#define LIB_DRV_ROOTSWAP_TESTS_ROOTSWAP_LINE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootapp/rootapp.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/drv/rootswap/tests/swap_kit.h"

enum {
    SW_CLIENTS = 20,
    SW_INPUT_CAP = 4096,
    SW_OUTPUT_CAP = 8192,
    SW_FRAME_CAP = 2048
};

typedef struct sw_client {
    unsigned char input[SW_INPUT_CAP];
    size_t input_len;
    size_t taken;
    unsigned char output[SW_OUTPUT_CAP];
    size_t output_len;
    bool closed;
} sw_client;

typedef struct sw_net {
    sw_client clients[SW_CLIENTS];
    uint32_t count;
    uint32_t next_accept;
    uint32_t listens;
    uint32_t closes;
    uint16_t bound_port;
    bool listener_open;
} sw_net;

typedef struct sw_app_seen {
    uint64_t mark;
    pageline_state state;
    uint32_t person_calls;
    uint32_t mark_calls;
    uint32_t state_calls;
    const void *mark_context;
    const void *state_context;
    root_page_log log;
    bool has_line;
    uint8_t reserved[7];
} sw_app_seen;

extern sw_net sw_net_state;
extern sw_app_seen sw_seen_a;
extern sw_app_seen sw_seen_b;
extern rootapp sw_seats[2];
extern bool sw_offer_cfg_b;
extern bool sw_cfg_b_has_line;
extern bool sw_drop_next_line_port;
extern unsigned char sw_frame_scratch[SW_FRAME_CAP];

__attribute__((warn_unused_result)) bool sw_line_start(bool with_b_line);
__attribute__((warn_unused_result)) bool sw_line_open_all(void);
__attribute__((warn_unused_result)) bool sw_line_turn_once(void);
__attribute__((warn_unused_result)) bool sw_line_turn_until(uint32_t wanted);
__attribute__((warn_unused_result)) bool sw_line_has_old_app(const void *area, size_t len);
__attribute__((warn_unused_result)) bool sw_line_feed(sw_client *client, const void *bytes, size_t len);
__attribute__((warn_unused_result)) size_t sw_line_frame(const char *text);
__attribute__((warn_unused_result)) const plis_sys_t *sw_line_net_table(void);
__attribute__((warn_unused_result)) uint8_t sw_line_running(void);

#endif

#ifndef LIB_SIM_HOSTSIM_TESTS_STREAM_H
#define LIB_SIM_HOSTSIM_TESTS_STREAM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/uistream/uistream.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum {
    STREAM_RECEIVED = EV_SCOPE_KINDS + 0,
    STREAM_REFUSED = EV_SCOPE_KINDS + 1,
    STREAM_CLOSED = EV_SCOPE_KINDS + 2,
    STREAM_ISSUER = EV_SCOPE_KINDS + 3,
    STREAM_UI_OPENED = EV_SCOPE_KINDS + 4,
    STREAM_UI_ACTION = EV_SCOPE_KINDS + 5,
    STREAM_UI_CLOSED = EV_SCOPE_KINDS + 6,
    STREAM_UI_VIEWER = EV_SCOPE_KINDS + 7,
    STREAM_DRIVER_ID = 9,
    STREAM_DRIVER_SLOT = 7,
    STREAM_SOCKET_SLOT = 8,
    STREAM_DRIVER_COUNT = 9,
    STREAM_MODE = 0600
};

typedef struct stream_view {
    int64_t count;
    uint32_t pad;
    uint32_t twice;
    uint64_t opened;
    uint64_t closed;
    uint64_t last_reason;
    uint64_t last_sent;
    uint64_t last_skipped;
    uint64_t last_drop;
    uint64_t viewers;
    ui_opened last_opened;
    ui_closed last_closed;
    ui_viewer last_viewer;
    uint64_t last_action_conn;
    uint64_t actions_before;
} stream_view;

typedef struct stream_setup {
    uistream_screens screens;
    uistream_viewer viewer;
    uint32_t pad;
    uint32_t twice;
} stream_setup;

extern hostsim uikit_sim;
extern hostsim_unix uikit_unix;
extern uistream uikit_driver;

__attribute__((warn_unused_result)) bool uikit_init(const stream_setup *setup);
__attribute__((warn_unused_result)) int32_t uikit_start(void);
void uikit_crashed(void);
__attribute__((warn_unused_result)) const stream_view *uikit_view_of(void);
__attribute__((warn_unused_result)) uint32_t uikit_kinds_in_file(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t uikit_lines_in_file(const char *line);
__attribute__((warn_unused_result)) bool uikit_actions_are(const char *const *lines, uint32_t count);
__attribute__((warn_unused_result)) bool uikit_replays_same(void);
void uikit_app_reset(uint32_t pad, uint32_t twice);
__attribute__((warn_unused_result)) const evhost_config *uikit_app_hosting(void);

#endif

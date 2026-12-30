#ifndef LIB_DRV_GUESTMON_GUESTMON_H
#define LIB_DRV_GUESTMON_GUESTMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/foreign.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/qmp/qmp_io.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"

enum {
    GUESTMON_DIR_MAX = 255,
    GUESTMON_SHOT_NAME_BYTES = 25,
    GUESTMON_PATH_MAX = GUESTMON_DIR_MAX + 1 + GUESTMON_SHOT_NAME_BYTES,
    GUESTMON_TX_CAP = 2048,
    GUESTMON_LINE_CAP = 1024,
    GUESTMON_PENDING_MAX = 16,
    GUESTMON_RESULT_MAX_BYTES = GUESTMON_SHOT_DONE_BYTES,
    GUESTMON_LISTING_CAP = 16,
    GUESTMON_TIMEOUT_DEFAULT_MS = 5000,
    GUESTMON_TIMEOUT_MIN_MS = 100,
    GUESTMON_TIMEOUT_MAX_MS = 60000,
    GUESTMON_BACKOFF_STEPS = 8,
    GUESTMON_READ_BUDGET = 16,
    GUESTMON_WRITE_BUDGET = 16,
    GUESTMON_RELEASE_CHUNK = 16,
    GUESTMON_RELEASE_GAP_MS = 20,
    GUESTMON_NEUTRAL_X = 32511,
    GUESTMON_NEUTRAL_Y = 32357,
    GUESTMON_BUTTONS = 3,
    GUESTMON_RELEASE_TOTAL = GUESTMON_KEY_CODE_MAX + GUESTMON_BUTTONS
};

typedef enum guestmon_state {
    GUESTMON_ST_DOWN = 0,
    GUESTMON_ST_CONNECTING,
    GUESTMON_ST_GREETING,
    GUESTMON_ST_CAPS_SEND,
    GUESTMON_ST_CAPS_WAIT,
    GUESTMON_ST_READY
} guestmon_state;

typedef enum guestmon_req_kind {
    GUESTMON_REQ_NONE = 0,
    GUESTMON_REQ_MOVE,
    GUESTMON_REQ_BUTTON,
    GUESTMON_REQ_KEY,
    GUESTMON_REQ_SHOT,
    GUESTMON_REQ_RELEASE
} guestmon_req_kind;

typedef enum guestmon_key_code {
    GUESTMON_KEY_NONE = 0,
    GUESTMON_KEY_A = 1, GUESTMON_KEY_B = 2, GUESTMON_KEY_C = 3, GUESTMON_KEY_D = 4, GUESTMON_KEY_E = 5,
    GUESTMON_KEY_F = 6, GUESTMON_KEY_G = 7, GUESTMON_KEY_H = 8, GUESTMON_KEY_I = 9, GUESTMON_KEY_J = 10,
    GUESTMON_KEY_K = 11, GUESTMON_KEY_L = 12, GUESTMON_KEY_M = 13, GUESTMON_KEY_N = 14, GUESTMON_KEY_O = 15,
    GUESTMON_KEY_P = 16, GUESTMON_KEY_Q = 17, GUESTMON_KEY_R = 18, GUESTMON_KEY_S = 19, GUESTMON_KEY_T = 20,
    GUESTMON_KEY_U = 21, GUESTMON_KEY_V = 22, GUESTMON_KEY_W = 23, GUESTMON_KEY_X = 24, GUESTMON_KEY_Y = 25,
    GUESTMON_KEY_Z = 26,
    GUESTMON_KEY_0 = 27, GUESTMON_KEY_1 = 28, GUESTMON_KEY_2 = 29, GUESTMON_KEY_3 = 30, GUESTMON_KEY_4 = 31,
    GUESTMON_KEY_5 = 32, GUESTMON_KEY_6 = 33, GUESTMON_KEY_7 = 34, GUESTMON_KEY_8 = 35, GUESTMON_KEY_9 = 36,
    GUESTMON_KEY_MINUS = 37, GUESTMON_KEY_EQUAL = 38, GUESTMON_KEY_LBRACKET = 39, GUESTMON_KEY_RBRACKET = 40,
    GUESTMON_KEY_BACKSLASH = 41, GUESTMON_KEY_SEMICOLON = 42, GUESTMON_KEY_APOSTROPHE = 43,
    GUESTMON_KEY_GRAVE = 44, GUESTMON_KEY_COMMA = 45, GUESTMON_KEY_PERIOD = 46, GUESTMON_KEY_SLASH = 47,
    GUESTMON_KEY_SPACE = 48,
    GUESTMON_KEY_ENTER = 49, GUESTMON_KEY_TAB = 50, GUESTMON_KEY_ESCAPE = 51, GUESTMON_KEY_BACKSPACE = 52,
    GUESTMON_KEY_DELETE = 53, GUESTMON_KEY_UP = 54, GUESTMON_KEY_DOWN = 55, GUESTMON_KEY_LEFT = 56,
    GUESTMON_KEY_RIGHT = 57, GUESTMON_KEY_HOME = 58, GUESTMON_KEY_END = 59, GUESTMON_KEY_PAGE_UP = 60,
    GUESTMON_KEY_PAGE_DOWN = 61, GUESTMON_KEY_SHIFT = 62, GUESTMON_KEY_CTRL = 63, GUESTMON_KEY_ALT = 64,
    GUESTMON_KEY_ALT_RIGHT = 65
} guestmon_key_code;

typedef struct guestmon_kinds {
    uint16_t system;
    uint16_t move_kind;
    uint16_t button_kind;
    uint16_t key_kind;
    uint16_t shot_kind;
    uint16_t done_kind;
    uint16_t shot_done_kind;
    uint16_t failed_kind;
    uint16_t up_kind;
    uint16_t down_kind;
    uint16_t vm_event_kind;
    uint16_t blob_stored_kind;
    uint16_t release_kind;
} guestmon_kinds;

typedef struct guestmon_config {
    evhost *host;
    ports_clock_t mono;
    qmp_port port;
    ports_kfs_t shots;
    ports_foreign shots_reader;
    blobs *blob_store;
    guestmon_kinds kinds;
    core_str_t socket_path;
    core_str_t shots_dir;
    uint32_t timeout_ms;
    uint32_t shot_width;
    uint32_t shot_height;
    uint32_t reserved;
} guestmon_config;

typedef struct guestmon_counts {
    uint64_t vm_stop;
    uint64_t vm_shutdown;
    uint64_t vm_reset;
    uint64_t other_events;
    uint64_t late_replies;
    uint64_t timeouts;
    uint64_t dropped_answers;
} guestmon_counts;

typedef struct guestmon_flight {
    uint64_t request_num;
    uint64_t cmd_id;
    uint64_t deadline_ms;
    guestmon_req_kind kind;
    bool active;
    bool keep_space;
    bool moved_away;
    uint16_t released;
    uint64_t send_at_ms;
    char shot_name[GUESTMON_SHOT_NAME_BYTES + 1u];
} guestmon_flight;

typedef struct guestmon_pending {
    uint16_t kind;
    uint16_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char payload[GUESTMON_RESULT_MAX_BYTES];
} guestmon_pending;

typedef struct guestmon {
    guestmon_config config;
    drv_inlet inlet;
    _Alignas(8) unsigned char held[GUESTMON_RESULT_MAX_BYTES];
    guestmon_pending pending[GUESTMON_PENDING_MAX];
    uint32_t pending_first;
    uint32_t pending_count;
    guestmon_state state;
    uint32_t timeout_ms;
    uint32_t backoff_step;
    size_t tx_len;
    size_t tx_off;
    uint64_t last_now_ms;
    uint64_t reconnect_at_ms;
    uint64_t handshake_deadline_ms;
    uint64_t handshake_cmd_id;
    uint64_t next_cmd_id;
    uint64_t session_num;
    uint64_t shot_counter;
    guestmon_flight flight;
    guestmon_counts counts;
    bool ready;
    bool down_emitted;
    size_t socket_path_len;
    size_t shots_dir_len;
    char socket_path[QMP_SOCKET_PATH_MAX + 1u];
    char shots_dir[GUESTMON_DIR_MAX + 1u];
    char tx_buf[GUESTMON_TX_CAP];
    char line_buf[GUESTMON_LINE_CAP];
    qmp_codec_scratch scratch;
    qmp_message rx_msg;
    ports_kfs_dirent_t listing[GUESTMON_LISTING_CAP];
    _Alignas(16) unsigned char shot_buf[GUESTMON_SHOT_MAX_BYTES];
} guestmon;

__attribute__((warn_unused_result)) bool guestmon_init(guestmon *driver, const guestmon_config *config);
__attribute__((warn_unused_result)) drv guestmon_driver(guestmon *driver);
void guestmon_take_delivery(guestmon *driver, const evhost_delivery *delivery);
void guestmon_turn_step(guestmon *driver, const drv_turn *turn);
__attribute__((warn_unused_result)) const char *guestmon_key_qcode(uint16_t key_code);
__attribute__((warn_unused_result)) bool guestmon_button_to_qmp(uint8_t button, qmp_button *out_button);
__attribute__((warn_unused_result)) uint32_t guestmon_backoff_delay(uint32_t step);
__attribute__((warn_unused_result)) guestmon_state guestmon_session_state(const guestmon *driver);
__attribute__((warn_unused_result)) bool guestmon_in_flight(const guestmon *driver);
__attribute__((warn_unused_result)) guestmon_counts guestmon_get_counts(const guestmon *driver);

#endif

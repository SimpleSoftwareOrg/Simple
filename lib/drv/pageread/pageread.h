#ifndef LIB_DRV_PAGEREAD_PAGEREAD_H
#define LIB_DRV_PAGEREAD_PAGEREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/fmt/pagetree/pagetree.h"
#include "lib/io/qmp/qmp_io.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"

enum {
    PAGEREAD_WAITING_MOST = 8,
    PAGEREAD_PENDING_MOST = 32,
    PAGEREAD_LIMIT_MS = 6000,
    PAGEREAD_RETRY_MS = 200,
    PAGEREAD_WAIT_MS = 20,
    PAGEREAD_IDLE_MS = 1000,
    PAGEREAD_QUESTION_CAP = 640,
    PAGEREAD_RX_CAP = PAGETREE_LINE_MAX + 2,
    PAGEREAD_LINES_PER_TURN = PAGETREE_ITEMS_MAX + 100
};

typedef struct pageread_kinds {
    uint16_t system;
    uint16_t wanted_kind;
    uint16_t cancel_kind;
    uint16_t done_kind;
} pageread_kinds;

typedef struct pageread_question {
    uint32_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char bytes[PAGEREAD_WANTED_MOST];
} pageread_question;

typedef void (*pageread_fill_fn)(void *context, const evhost_delivery *event, pageread_question *question);

typedef struct pageread_fill_ops {
    pageread_fill_fn fill;
} pageread_fill_ops;

typedef struct pageread_config {
    evhost *host;
    ports_clock_t mono;
    const qmp_sys *sys;
    void *sys_context;
    core_str_t socket_path;
    pageread_kinds kinds;
    const pageread_fill_ops *fill;
    void *fill_context;
    uint32_t limit_ms;
    uint32_t reserved;
} pageread_config;

typedef struct pageread_counts {
    uint64_t late_answers;
    uint64_t dropped_answers;
} pageread_counts;

typedef struct pageread_item {
    pagetree_role role;
    core_str_t name;
} pageread_item;

typedef struct pageread_request {
    pageread_wanted fixed;
    core_str_t name;
    core_str_t host;
    core_str_t path;
    core_str_t mark;
    core_str_t link_host;
    core_str_t link_path;
    pageread_item items[PAGEREAD_ITEMS_MOST];
    uint32_t item_count;
    pagetree_host_list frames;
} pageread_request;

typedef enum pageread_stage {
    PAGEREAD_STAGE_NONE = 0,
    PAGEREAD_STAGE_CONNECT,
    PAGEREAD_STAGE_SEND,
    PAGEREAD_STAGE_RECEIVE
} pageread_stage;

typedef struct pageread {
    pageread_config config;
    drv_inlet inlet;
    _Alignas(8) unsigned char held[PAGEREAD_DONE_BYTES];
    pageread_done pending[PAGEREAD_PENDING_MOST];
    uint32_t pending_first;
    uint32_t pending_count;
    pageread_question waiting[PAGEREAD_WAITING_MOST];
    uint32_t waiting_first;
    uint32_t waiting_count;
    pageread_question current;
    pageread_question filled;
    pageread_request request;
    pageread_stage stage;
    uint32_t number;
    uint64_t deadline_ms;
    uint64_t retry_at_ms;
    size_t question_len;
    size_t question_sent;
    bool header_taken;
    bool ready;
    pageread_counts counts;
    char socket_path[QMP_SOCKET_PATH_MAX + 1u];
    char question[PAGEREAD_QUESTION_CAP];
    qmp_io line;
    char received[PAGEREAD_RX_CAP];
    char answer_line[PAGETREE_LINE_MAX];
    pagetree_reader reader;
    pagetree_doc doc;
} pageread;

__attribute__((warn_unused_result)) bool pageread_init(pageread *driver, const pageread_config *config);
__attribute__((warn_unused_result)) drv pageread_driver(pageread *driver);
__attribute__((warn_unused_result)) bool pageread_asking(const pageread *driver);
__attribute__((warn_unused_result)) pageread_counts pageread_get_counts(const pageread *driver);

#endif

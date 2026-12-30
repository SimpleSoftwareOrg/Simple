#ifndef APPS_DEMO_APP_DEMO_SERVED_SIZES_H
#define APPS_DEMO_APP_DEMO_SERVED_SIZES_H

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/demo_group.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

enum {
    SERVED_GROUP_BYTES = 2097152,
    SERVED_WINDOW_BYTES = 73728,
    SERVED_BLOCK_BYTES = 4096,
    SERVED_WINDOWS = DEMO_SERVED_FRONT + 2,
    SERVED_INBOX_BYTES = 8192 + 4096 + 131072,
    SERVED_HOST_BYTES = SERVED_GROUP_BYTES + RAWFILE_COMMIT_BYTES + SERVED_WINDOWS * SERVED_WINDOW_BYTES +
                        SERVED_INBOX_BYTES,
    SERVED_REPLAY_BYTES = 2 * (SERVED_GROUP_BYTES + RAWFILE_COMMIT_BYTES) + SERVED_WINDOWS * SERVED_WINDOW_BYTES,
    SERVED_MEMORY_BYTES = SERVED_HOST_BYTES > SERVED_REPLAY_BYTES ? SERVED_HOST_BYTES : SERVED_REPLAY_BYTES
};

typedef union served_scratch {
    mcpserve_scratch serve;
    reply_scratch reply;
    counts_ask_scratch ask;
    declare_scratch declare;
    signin_fetch_scratch fetch;
    signin_scratch signin;
    http_route_scratch route;
} served_scratch;

#endif

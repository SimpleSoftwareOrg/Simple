#ifndef LIB_DRV_ROOTLOAD_ROOTLOAD_H
#define LIB_DRV_ROOTLOAD_ROOTLOAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootapp/rootapp.h"
#include "lib/drv/rootload/rootorder.h"
#include "lib/io/posix_dl/posix_dl.h"

enum { ROOTLOAD_REST_MS = 200000, ROOTLOAD_SENTENCE_BYTES = 320, ROOTLOAD_LABEL_BYTES = 17, ROOTLOAD_ROOMS = 2 };

typedef struct rootload_place {
    const char *folder;
    uint64_t after;
    const char *digest;
    bool own_allowed;
} rootload_place;

typedef struct rootload {
    pdl_file file;
    rootorder order;
    const rootapp_export *exported;
    bool may_pass;
    bool is_gone;
    char label[ROOTLOAD_LABEL_BYTES];
    char sentence[ROOTLOAD_SENTENCE_BYTES];
} rootload;

typedef struct rootload_pages {
    void *start;
    size_t bytes;
} rootload_pages;

typedef struct rootload_host {
    const char *program;
    const evseat_room *rooms;
    const rootload_pages *pages;
    const rootload_pages *page_rooms;
    uint32_t rest_ms;
    bool own_folder_allowed;
    bool local_allowed;
} rootload_host;

__attribute__((warn_unused_result)) bool rootload_peek(rootload *load, const rootload_place *place);
__attribute__((warn_unused_result)) bool rootload_ordered(rootload *load, const rootload_place *place);
__attribute__((warn_unused_result)) bool rootload_begin(rootload *load, const rootload_place *place);
__attribute__((warn_unused_result)) rootapp_state rootload_turn(rootload *load);
__attribute__((warn_unused_result)) bool rootload_close(rootload *load);
__attribute__((warn_unused_result)) int32_t rootload_main(const rootload_host *host, int32_t count, char **words);

#endif

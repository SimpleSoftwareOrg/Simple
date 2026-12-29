#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_SHARED_REVIEWS_SHARED_TOKEN_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_SHARED_REVIEWS_SHARED_TOKEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

enum {
    REVIEWS_SHARED_TOKEN_TAIL_MAX = 1024,
    REVIEWS_SHARED_TOKEN_LIFE_MAX_S = 86400,
    REVIEWS_SHARED_TOKEN_ERROR_MAX = 64
};

typedef struct reviews_shared_token {
    outcall_request fixed;
    uint32_t tail_bytes;
    uint32_t reserved;
    char tail[REVIEWS_SHARED_TOKEN_TAIL_MAX];
} reviews_shared_token;

__attribute__((warn_unused_result)) bool reviews_shared_token_build(const outcall_go *going, uint64_t go_seq, reviews_shared_token *token);
__attribute__((warn_unused_result)) bool reviews_shared_put_target(cred_writer *writer, reviews_shared_target target);

#endif

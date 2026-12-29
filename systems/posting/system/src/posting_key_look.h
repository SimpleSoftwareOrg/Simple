#ifndef SYSTEMS_POSTING_SYSTEM_SRC_POSTING_KEY_LOOK_H
#define SYSTEMS_POSTING_SYSTEM_SRC_POSTING_KEY_LOOK_H

#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/system/posting_system.h"

typedef struct posting_key_sources {
    const chan_keys_state *keys;
    const chan_sync_book *book;
    const posting_content_state *content;
    const notices_state *notices;
} posting_key_sources;

__attribute__((warn_unused_result)) bool posting_key_look_from(const posting_key_sources *sources, uint32_t number, posting_key_look *look);

#endif

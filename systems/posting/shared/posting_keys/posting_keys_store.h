#ifndef SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H
#define SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/channels/catalog/channels_catalog.h"

uint32_t posting_keys_lacking(uint32_t lacking, const channels_store_seen *event);
bool posting_keys_one_came(uint32_t lacking, const channels_store_seen *event);

#endif

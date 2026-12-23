#include "systems/posting/editorial/editorial_inputs/editorial_notices.h"

static const int64_t CHAT_HIGH = -1000000000001;
static const int64_t CHAT_LOW = -1999999999999;
static const int64_t SMALL_GROUP_LOW = -999999999999;

bool editorial_notices_chat_valid(int64_t chat_id) {
    return (chat_id >= CHAT_LOW && chat_id <= CHAT_HIGH) || (chat_id >= SMALL_GROUP_LOW && chat_id < 0);
}

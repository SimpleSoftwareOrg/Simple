#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

static const char BAD_CHAT[] = "Refused: chat is the number of a private group, like -1001234567890 (no name, no link); \"\" takes it away.\n";
static const char BAD_SWITCH[] = "Refused: enabled is true or false.\n";
static const char STILL_ON[] = "Refused: first switch the messages off (enabled false), then take the chat away.\n";
static const char NO_CHAT[] = "Refused: the messages need a chat first (chat).\n";
static const char SAME_CHAT[] = "Refused: posts go out in this chat. The messages about alerts need a private group of the staff.\n";
static const char NAMED_CHAT[] =
    "Refused: a channel destination is written as a name, so it cannot be compared with this chat. "
    "Give every chat destination as its number (-100...) first.\n";
static const char NO_ZONE[] = "Refused: set the time zone first (kind zone).\n";
static const char NOBODY[] = "Refused: nobody may approve posts yet, so nobody could act on a message.\n";

static bool read_chat(notice_setup_run *run, int64_t *chat_id) {
    const args_field field = {.name = "chat", .missing = NULL, .wrong = BAD_CHAT, .bad = BAD_CHAT};
    core_str_t text = {0};
    if (args_value(&run->reader, "chat") == NULL) return true;
    if (args_string(&run->reader, &field, &text) != ARGS_GIVEN) return false;
    if (text.len == 0u) {
        *chat_id = 0;
        return true;
    }
    return staff_chat_read(text, chat_id);
}

static bool read_switch(notice_setup_run *run, uint8_t *enabled) {
    const args_field field = {.name = "enabled", .missing = NULL, .wrong = BAD_SWITCH, .bad = BAD_SWITCH};
    bool wanted = false;
    if (args_value(&run->reader, "enabled") == NULL) return true;
    if (args_bool(&run->reader, &field, &wanted) != ARGS_GIVEN) return false;
    *enabled = wanted ? 1u : 0u;
    return true;
}

static const char *why_not_chat(const notice_setup_run *run, int64_t chat_id) {
    staff_chat_clash clash = staff_chat_meets(&run->facts.words.content->places, chat_id);
    if (clash == STAFF_CHAT_SAME) return SAME_CHAT;
    return clash == STAFF_CHAT_NAMED ? NAMED_CHAT : NULL;
}

static const char *why_not_on(const notice_setup_run *run) {
    if (run->facts.words.rules->zone_set == 0) return NO_ZONE;
    return posting_ask_approver_count(run->facts.access) == 0u ? NOBODY : NULL;
}

const char *notice_setup_switch(notice_setup_run *run, const editorial_notices_set *before, editorial_notices_set *after) {
    const char *why = NULL;
    if (!read_chat(run, &after->chat_id)) return BAD_CHAT;
    if (!read_switch(run, &after->enabled)) return BAD_SWITCH;
    if (after->enabled != 0u && after->chat_id == 0) return before->chat_id != 0 ? STILL_ON : NO_CHAT;
    if (after->chat_id != before->chat_id || after->enabled > before->enabled) why = why_not_chat(run, after->chat_id);
    if (why == NULL && after->enabled > before->enabled) why = why_not_on(run);
    return why;
}

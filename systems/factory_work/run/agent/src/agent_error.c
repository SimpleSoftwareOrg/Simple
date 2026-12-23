#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/agent/src/agent_inner.h"

enum {
    AGENT_STATUS_UNAUTHORIZED = 401,
    AGENT_STATUS_FORBIDDEN = 403,
    AGENT_STATUS_TOO_MANY = 429,
    AGENT_STATUS_SERVER_FIRST = 500,
    AGENT_STATUS_SERVER_LAST = 599
};

enum {
    AGENT_FLAG_TYPE_AUTH = 1,
    AGENT_FLAG_TYPE_PROVIDER = 2,
    AGENT_FLAG_TEXT_AUTH = 4,
    AGENT_FLAG_TEXT_QUOTA = 8,
    AGENT_FLAG_TEXT_PROVIDER = 16,
    AGENT_FLAG_TYPE_QUOTA = 32
};

typedef struct agent_flag_text {
    const char *text;
    uint8_t flag;
} agent_flag_text;

static const agent_flag_text agent_type_texts[] = {
    {"provider.auth", AGENT_FLAG_TYPE_AUTH}, {"autherror", AGENT_FLAG_TYPE_AUTH},
    {"provider.quota", AGENT_FLAG_TYPE_QUOTA}, {"provider.internal", AGENT_FLAG_TYPE_PROVIDER},
};

static const agent_flag_text agent_message_texts[] = {
    {"invalid credential", AGENT_FLAG_TEXT_AUTH}, {"unauthorized", AGENT_FLAG_TEXT_AUTH},
    {"authentication_error", AGENT_FLAG_TEXT_AUTH}, {"authentication failed", AGENT_FLAG_TEXT_AUTH},
    {"quota", AGENT_FLAG_TEXT_QUOTA}, {"usage limit", AGENT_FLAG_TEXT_QUOTA},
    {"server_error", AGENT_FLAG_TEXT_PROVIDER}, {"network connection lost", AGENT_FLAG_TEXT_PROVIDER},
};

static void agent_lower(agent_scan *scan) {
    for (uint8_t index = 0; index < scan->capture_len; index++) {
        unsigned char letter = scan->capture[index];
        if (letter >= 'A' && letter <= 'Z') scan->capture[index] = (letter + ('a' - 'A')) & UINT8_MAX;
    }
}

static bool agent_equals(const agent_scan *scan, const char *text) {
    size_t len = strlen(text);
    return len == scan->capture_len && memcmp(scan->capture, text, len) == 0;
}

static bool agent_holds(const agent_scan *scan, const char *needle) {
    size_t len = strlen(needle);
    for (size_t start = 0; start + len <= scan->capture_len; start++) {
        if (memcmp(scan->capture + start, needle, len) == 0) return true;
    }
    return false;
}

void agent_error_text(agent_scan *scan) {
    bool message = scan->target == AGENT_TARGET_ERROR_MESSAGE;
    const agent_flag_text *texts = message ? agent_message_texts : agent_type_texts;
    size_t count = message ? sizeof agent_message_texts / sizeof agent_message_texts[0]
                           : sizeof agent_type_texts / sizeof agent_type_texts[0];
    agent_lower(scan);
    for (size_t index = 0; index < count; index++) {
        bool hit = message ? agent_holds(scan, texts[index].text) : agent_equals(scan, texts[index].text);
        if (hit) scan->error_flags = (scan->error_flags | texts[index].flag) & UINT8_MAX;
    }
}

static uint8_t agent_error_by_status(uint16_t status) {
    if (status == AGENT_STATUS_UNAUTHORIZED || status == AGENT_STATUS_FORBIDDEN) return AGENT_ERROR_AUTH;
    if (status == AGENT_STATUS_TOO_MANY) return AGENT_ERROR_QUOTA;
    if (status >= AGENT_STATUS_SERVER_FIRST && status <= AGENT_STATUS_SERVER_LAST) return AGENT_ERROR_PROVIDER;
    return AGENT_ERROR_NONE;
}

uint8_t agent_error_of(const agent_scan *scan) {
    uint8_t by_status = agent_error_by_status(scan->status);
    uint8_t flags = scan->error_flags;
    if (by_status != AGENT_ERROR_NONE) return by_status;
    if ((flags & (AGENT_FLAG_TYPE_AUTH | AGENT_FLAG_TEXT_AUTH)) != 0u) return AGENT_ERROR_AUTH;
    if ((flags & (AGENT_FLAG_TYPE_QUOTA | AGENT_FLAG_TEXT_QUOTA)) != 0u) return AGENT_ERROR_QUOTA;
    if ((flags & (AGENT_FLAG_TYPE_PROVIDER | AGENT_FLAG_TEXT_PROVIDER)) != 0u) return AGENT_ERROR_PROVIDER;
    return AGENT_ERROR_OTHER;
}

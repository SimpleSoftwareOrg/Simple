#include <stddef.h>

#include "systems/posting/editorial/draft_event/draft_event.h"

static const uint64_t DRAFT_EVENT_DIGEST_START = UINT64_C(0xCBF29CE484222325);
static const uint64_t DRAFT_EVENT_DIGEST_STEP = UINT64_C(0x100000001B3);

static uint64_t add_bytes(uint64_t digest, const void *bytes, size_t count) {
    const unsigned char *next = bytes;
    uint64_t sum = digest;
    for (size_t index = 0; index < count; index++) sum = (sum ^ next[index]) * DRAFT_EVENT_DIGEST_STEP;
    return sum;
}

static uint64_t digest_texts(uint64_t start, const drafting_event *event) {
    uint64_t digest = add_bytes(start, event->djs, sizeof event->djs);
    digest = add_bytes(digest, event->description_en, sizeof event->description_en);
    digest = add_bytes(digest, event->description_bg, sizeof event->description_bg);
    digest = add_bytes(digest, event->short_description_en, sizeof event->short_description_en);
    digest = add_bytes(digest, event->short_description_bg, sizeof event->short_description_bg);
    digest = add_bytes(digest, event->dress_code, sizeof event->dress_code);
    return add_bytes(digest, event->dress_code_bg, sizeof event->dress_code_bg);
}

uint64_t draft_event_digest(const drafting_event *event, posting_event_fact_kind kind) {
    uint64_t digest = DRAFT_EVENT_DIGEST_START;
    switch (kind) {
    case POSTING_EVENT_CORE:
        digest = add_bytes(digest, &event->core.start_utc, sizeof event->core.start_utc);
        return add_bytes(digest, &event->core.end_utc, sizeof event->core.end_utc);
    case POSTING_EVENT_NAME: return add_bytes(digest, event->name, sizeof event->name);
    case POSTING_EVENT_SLUG: return add_bytes(digest, event->slug, sizeof event->slug);
    case POSTING_EVENT_CONTENT: return digest_texts(digest, event);
    case POSTING_EVENT_TICKETS: return add_bytes(digest, event->tickets, sizeof event->tickets);
    case POSTING_EVENT_IMAGES: return add_bytes(digest, event->images, sizeof event->images);
    default: return digest;
    }
}

uint8_t draft_event_changed_bit(posting_event_fact_kind kind) {
    switch (kind) {
    case POSTING_EVENT_CORE: return DRAFT_EVENT_CHANGED_CORE;
    case POSTING_EVENT_NAME: return DRAFT_EVENT_CHANGED_NAME;
    case POSTING_EVENT_SLUG: return DRAFT_EVENT_CHANGED_PAGE;
    case POSTING_EVENT_CONTENT: return DRAFT_EVENT_CHANGED_TEXTS;
    case POSTING_EVENT_TICKETS: return DRAFT_EVENT_CHANGED_PRICES;
    case POSTING_EVENT_IMAGES: return DRAFT_EVENT_CHANGED_PICTURES;
    default: return 0;
    }
}

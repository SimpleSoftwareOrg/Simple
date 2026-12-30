#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_VIBER_EVENTS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_VIBER_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    POSTING_VIBER_EVENT_START_UTC = 1800000000,
    POSTING_VIBER_EVENT_TEXT_MAX = 1024,
    POSTING_VIBER_EVENT_URL_MAX = 512
};

__attribute__((warn_unused_result)) bool posting_viber_events_setup(void);
__attribute__((warn_unused_result)) bool posting_viber_events_seed_image(uint32_t number, const char *variant, const char *url);
__attribute__((warn_unused_result)) bool posting_viber_events_draft(uint32_t number, const char *text, const char *variant);
__attribute__((warn_unused_result)) bool posting_viber_events_approve(uint32_t number, const char *text, const char *variant, const char *url);
__attribute__((warn_unused_result)) bool posting_viber_events_schedule(uint32_t number, int64_t due_utc);
__attribute__((warn_unused_result)) bool posting_viber_events_publish_text(uint32_t number, const char *text, int64_t due_utc);
__attribute__((warn_unused_result)) bool posting_viber_events_publish_picture(uint32_t number, const char *text, const char *url, int64_t due_utc);
__attribute__((warn_unused_result)) bool posting_viber_events_token_in_log(void);
__attribute__((warn_unused_result)) bool posting_viber_events_token_in_states(void);
__attribute__((warn_unused_result)) uint32_t posting_viber_events_count_kind(uint16_t kind);

#endif

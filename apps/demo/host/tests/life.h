#ifndef APPS_DEMO_HOST_TESTS_LIFE_H
#define APPS_DEMO_HOST_TESTS_LIFE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LIFE_ANSWER_BYTES = 8192, LIFE_NOT_ENDED = -1000 };

typedef struct life_answer {
    char text[LIFE_ANSWER_BYTES];
    size_t length;
} life_answer;

extern const char life_hello[];
extern const char *life_access;

__attribute__((warn_unused_result)) bool life_start(void);
__attribute__((warn_unused_result)) int32_t life_start_traced(void);
__attribute__((warn_unused_result)) bool life_save(void);
__attribute__((warn_unused_result)) bool life_restore(void);
__attribute__((warn_unused_result)) const char *life_counter(const char *action, uint32_t counter);
__attribute__((warn_unused_result)) bool life_serves(void);
__attribute__((warn_unused_result)) uint16_t life_free_port(void);
__attribute__((warn_unused_result)) int32_t life_connect(uint16_t wanted);
__attribute__((warn_unused_result)) bool life_said(const char *text);
__attribute__((warn_unused_result)) bool life_said_times(const char *text, uint32_t times);
__attribute__((warn_unused_result)) bool life_watch(void);
__attribute__((warn_unused_result)) bool life_next_change(void);
__attribute__((warn_unused_result)) const char *life_words(void);
__attribute__((warn_unused_result)) int32_t life_send(const char *body);
__attribute__((warn_unused_result)) int32_t life_send_half(const char *body);
__attribute__((warn_unused_result)) bool life_send_rest(int32_t client);
__attribute__((warn_unused_result)) bool life_answer_of(int32_t client, life_answer *answer);
__attribute__((warn_unused_result)) bool life_ask(const char *body, life_answer *answer);
__attribute__((warn_unused_result)) int32_t life_ended(void);
__attribute__((warn_unused_result)) bool life_runs(void);
__attribute__((warn_unused_result)) int32_t life_stop(void);
__attribute__((warn_unused_result)) uint16_t life_port(void);
__attribute__((warn_unused_result)) int32_t life_hold_port(void);
void life_rests(uint32_t milliseconds);
void life_kill(void);
void life_ends_with(int32_t test);

#endif

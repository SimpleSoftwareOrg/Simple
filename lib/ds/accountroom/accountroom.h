#ifndef LIB_DS_ACCOUNTROOM_ACCOUNTROOM_H
#define LIB_DS_ACCOUNTROOM_ACCOUNTROOM_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ACCOUNTROOM_ACCOUNTS = 64,
    ACCOUNTROOM_WINDOWS = 4,
    ACCOUNTROOM_NO_WINDOW = ACCOUNTROOM_WINDOWS,
    ACCOUNTROOM_KINDS = 8,
    ACCOUNTROOM_WHOLE_PPM = 1000000,
    ACCOUNTROOM_HOUR_MOST_PPM = 1000000000
};

static const uint64_t ACCOUNTROOM_LENGTH_MOST_US = 8640000000000;

typedef struct accountroom_window {
    int64_t sampled_us;
    int64_t reset_us;
    uint64_t length_us;
    uint32_t left_ppm;
    uint32_t fresh_ppm;
    uint64_t hour_ppm[ACCOUNTROOM_KINDS];
    bool hour_known[ACCOUNTROOM_KINDS];
    bool left_known;
} accountroom_window;

typedef struct accountroom_account {
    uint32_t window_count;
    accountroom_window window[ACCOUNTROOM_WINDOWS];
} accountroom_account;

typedef struct accountroom_question {
    int64_t now_us;
    uint64_t fresh_us;
    uint64_t run_us;
    uint32_t kind;
    bool needs_agent;
} accountroom_question;

typedef enum { ACCOUNTROOM_UNKNOWN = 0, ACCOUNTROOM_ROOM, ACCOUNTROOM_FULL, ACCOUNTROOM_NOT_NEEDED } accountroom_verdict;

typedef struct accountroom_answer {
    accountroom_verdict verdict;
    uint32_t narrowest;
    uint64_t side_by_side;
    uint64_t agent_ms[ACCOUNTROOM_WINDOWS];
    bool known[ACCOUNTROOM_WINDOWS];
} accountroom_answer;

__attribute__((warn_unused_result)) accountroom_answer accountroom_of(const accountroom_account *account, const accountroom_question *question);
__attribute__((warn_unused_result)) bool accountroom_of_all(const accountroom_account *accounts, uint32_t count, const accountroom_question *question,
                                                            accountroom_answer *answers);

#endif

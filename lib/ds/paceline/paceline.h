#ifndef LIB_DS_PACELINE_PACELINE_H
#define LIB_DS_PACELINE_PACELINE_H

#include <stdbool.h>
#include <stdint.h>

enum { PACELINE_WHOLE_PPM = 1000000 };

static const uint64_t PACELINE_HOUR_US = 3600000000;
static const uint64_t PACELINE_LENGTH_MOST_US = 8640000000000;

typedef struct paceline_rule {
    uint32_t goal_ppm;
    uint32_t apart_ppm;
    uint32_t back_ppm;
    uint32_t ahead_ppm;
    uint32_t reserve_ppm;
    uint64_t apart_us;
    uint64_t open_us;
    uint64_t fresh_us;
} paceline_rule;

typedef struct paceline_reading {
    int64_t sampled_us;
    int64_t reset_us;
    uint64_t length_us;
    uint64_t pace_ppm_per_hour;
    uint32_t used_ppm;
    bool used_known;
    bool reset_known;
    bool pace_known;
} paceline_reading;

typedef struct paceline_forecast {
    uint64_t at_reset_ppm;
    bool known;
} paceline_forecast;

typedef enum { PACELINE_UNKNOWN = 0, PACELINE_FITS, PACELINE_FAST, PACELINE_SLOW } paceline_pace;

typedef struct paceline_state {
    int64_t since_us;
    int64_t sampled_us;
    paceline_pace side;
    paceline_pace pace;
} paceline_state;

_Static_assert(sizeof(paceline_state) == 24, "a state is 24 bytes");

typedef enum {
    PACELINE_NO_WORD = 0,
    PACELINE_WORD_RUN,
    PACELINE_WORD_SLOW,
    PACELINE_WORD_STOP,
    PACELINE_WORD_MORE
} paceline_word;

typedef struct paceline_limit {
    int64_t answered_us;
    int64_t reset_us;
    bool answered;
    bool reset_known;
} paceline_limit;

typedef struct paceline_question {
    paceline_limit limit;
    paceline_word word;
    uint32_t reserved_ppm;
    uint32_t expected_ppm;
    bool begun;
} paceline_question;

typedef enum {
    PACELINE_START_UNKNOWN = 0,
    PACELINE_START_NOW,
    PACELINE_START_STOPPED,
    PACELINE_START_LIMITED,
    PACELINE_START_TOO_FAST,
    PACELINE_START_NO_ROOM
} paceline_start;

typedef struct paceline_answer {
    paceline_start start;
    bool more_wanted;
} paceline_answer;

__attribute__((warn_unused_result)) paceline_rule paceline_usual(void);
__attribute__((warn_unused_result)) paceline_forecast paceline_forecast_of(const paceline_rule *rule, const paceline_reading *reading, int64_t now_us);
void paceline_note(const paceline_rule *rule, paceline_state *state, const paceline_reading *reading, int64_t now_us);
__attribute__((warn_unused_result)) paceline_pace paceline_follow(const paceline_rule *rule, paceline_state *state, const paceline_reading *reading,
                                                                  int64_t now_us);
__attribute__((warn_unused_result)) paceline_answer paceline_may_start(const paceline_rule *rule, const paceline_reading *reading,
                                                                       const paceline_question *question, int64_t now_us);

#endif

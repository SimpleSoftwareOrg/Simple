#ifndef LIB_DS_NOTICESEND_NOTICESEND_H
#define LIB_DS_NOTICESEND_NOTICESEND_H

#include <stdbool.h>
#include <stdint.h>

enum {
    NOTICESEND_TIMES = 3,
    NOTICESEND_DAY_MIN = 1440,
    NOTICESEND_AGAIN_S = 900,
    NOTICESEND_JOIN_SILENT_S = 120,
    NOTICESEND_JOIN_SOUND_S = 600,
    NOTICESEND_SOUNDS_S = 43200
};

typedef struct noticesend_habits {
    uint32_t night_from;
    uint32_t night_to;
    uint32_t send_at[NOTICESEND_TIMES];
    bool sounds;
} noticesend_habits;

typedef struct noticesend_open {
    uint64_t again_s;
    uint32_t told;
    uint32_t loud;
    uint32_t again;
    uint32_t quick;
    uint32_t calm;
    uint32_t calm_local_min;
} noticesend_open;

typedef struct noticesend_before {
    uint64_t message_s;
    uint64_t sound_s;
    uint64_t sound_before_s;
} noticesend_before;

typedef struct noticesend_clock {
    uint64_t now_s;
    uint32_t local_min;
} noticesend_clock;

typedef enum { NOTICESEND_REFUSED = 0, NOTICESEND_WAIT, NOTICESEND_SEND } noticesend_move;

typedef struct noticesend_answer {
    uint64_t count;
    uint64_t until_s;
    uint64_t until_local_min;
    noticesend_move move;
    bool sound;
    bool too_many;
} noticesend_answer;

__attribute__((warn_unused_result)) noticesend_habits noticesend_usual(void);
__attribute__((warn_unused_result)) noticesend_answer noticesend_next(const noticesend_habits *habits, const noticesend_open *open,
                                                                      const noticesend_before *before, const noticesend_clock *clock);

#endif

#ifndef LIB_DS_LANDBLAME_LANDBLAME_H
#define LIB_DS_LANDBLAME_LANDBLAME_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDBLAME_STEPS = 17, LANDBLAME_FEWEST_REDS = 3, LANDBLAME_MOST_REDS = 8 };

typedef struct landblame_seen {
    uint8_t reds;
    uint8_t red_machines;
    bool green;
} landblame_seen;

typedef struct landblame_question {
    landblame_seen steps[LANDBLAME_STEPS];
    uint32_t count;
    landblame_seen alone;
    uint32_t alone_step;
    uint32_t machines;
    uint32_t needed_reds;
} landblame_question;

typedef enum {
    LANDBLAME_NO_QUESTION = 0,
    LANDBLAME_RUN_STEP,
    LANDBLAME_RUN_ALONE,
    LANDBLAME_CHANGE,
    LANDBLAME_TOGETHER,
    LANDBLAME_UNSTEADY,
    LANDBLAME_MAIN
} landblame_kind;

typedef struct landblame_answer {
    landblame_kind kind;
    uint32_t step;
    bool other_machine;
} landblame_answer;

__attribute__((warn_unused_result)) landblame_answer landblame_next(const landblame_question *question);

#endif

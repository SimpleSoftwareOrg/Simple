#ifndef LIB_DRV_ALIVEBEAT_ALIVEBEAT_H
#define LIB_DRV_ALIVEBEAT_ALIVEBEAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { ALIVEBEAT_PLACE_MOST = 107, ALIVEBEAT_WORDS_MOST = 32 };

typedef struct alivebeat_port {
    void *context;
    bool (*send)(void *context, core_str_t place, core_str_t words);
} alivebeat_port;

typedef struct alivebeat_settings {
    core_str_t place;
    core_str_t watchdog_us;
    alivebeat_port port;
} alivebeat_settings;

typedef enum {
    ALIVEBEAT_OFF = 0,
    ALIVEBEAT_STARTING,
    ALIVEBEAT_READY_WAITS,
    ALIVEBEAT_RUNNING,
    ALIVEBEAT_STOPPED
} alivebeat_state;

typedef struct alivebeat {
    core_str_t place;
    alivebeat_port port;
    uint64_t every_ms;
    uint64_t sent_ms;
    alivebeat_state state;
    bool turn_done;
    bool append_failed;
} alivebeat;

extern const alivebeat_port alivebeat_datagram;

__attribute__((warn_unused_result)) uint64_t alivebeat_every_ms(core_str_t watchdog_us);
void alivebeat_init(alivebeat *beat, const alivebeat_settings *settings);
void alivebeat_ready(alivebeat *beat);
void alivebeat_turn_done(alivebeat *beat);
void alivebeat_appended(alivebeat *beat, bool good);
void alivebeat_send(alivebeat *beat, uint64_t now_ms);
__attribute__((warn_unused_result)) bool alivebeat_stopping(alivebeat *beat);

#endif

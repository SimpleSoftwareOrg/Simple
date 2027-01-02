#ifndef SYSTEMS_POSTING_SHARED_POSTING_STOPS_POSTING_STOPS_H
#define SYSTEMS_POSTING_SHARED_POSTING_STOPS_POSTING_STOPS_H

#include <stdint.h>

enum { POSTING_STOPS_CHANNELS = 16, POSTING_STOPS_KEPT = 4, POSTING_STOPS_BYTES = 1920 };

typedef enum posting_stops_cause {
    POSTING_STOPS_OFF = 0,
    POSTING_STOPS_HALTED = 1,
    POSTING_STOPS_NONE = 2
} posting_stops_cause;

typedef enum posting_stops_key {
    POSTING_STOPS_KEY_FREE = 0,
    POSTING_STOPS_KEY_LOCKED = 1,
    POSTING_STOPS_KEY_AWAY = 2
} posting_stops_key;

typedef struct posting_stop {
    int64_t from_us;
    int64_t until_us;
    uint8_t cause;
    uint8_t reserved[7];
} posting_stop;

typedef struct posting_stops_channel {
    posting_stop past[POSTING_STOPS_KEPT];
    int64_t since_us;
    int64_t paused_until_us;
    uint32_t next;
    uint8_t cause;
    uint8_t key;
    uint8_t key_misses;
    uint8_t service;
} posting_stops_channel;

typedef struct posting_stops {
    posting_stops_channel channels[POSTING_STOPS_CHANNELS];
} posting_stops;

_Static_assert(sizeof(posting_stop) == 24, "a stop is 24 bytes");
_Static_assert(sizeof(posting_stops) == POSTING_STOPS_BYTES, "the stops have no hidden bytes");

void posting_stops_switch(posting_stops *stops, uint8_t channel, uint8_t enabled, int64_t time_us);
void posting_stops_halt(posting_stops *stops, uint8_t channel, int64_t time_us);
void posting_stops_resume(posting_stops *stops, uint8_t channel, int64_t time_us);
void posting_stops_pause(posting_stops *stops, uint8_t channel, int64_t time_us, uint32_t wait_s);
void posting_stops_serves(posting_stops *stops, uint8_t channel, uint8_t service);
__attribute__((warn_unused_result)) uint8_t posting_stops_service_of(const posting_stops *stops, uint8_t channel);
__attribute__((warn_unused_result)) uint64_t posting_stops_pause_left_s(const posting_stops *stops, uint8_t channel, int64_t utc);
void posting_stops_key_all(posting_stops *stops, posting_stops_key why);
void posting_stops_key_missed(posting_stops *stops, uint8_t channel);
void posting_stops_key_came(posting_stops *stops, uint8_t channel);
void posting_stops_key_store_open(posting_stops *stops);
__attribute__((warn_unused_result)) posting_stops_key posting_stops_key_of(const posting_stops *stops, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t posting_stops_at(const posting_stops *stops, uint8_t channel, int64_t utc);

#endif

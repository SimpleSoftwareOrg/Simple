#ifndef APPS_CLUB_FACE_SYSTEM_SYSTEM_CARD_H
#define APPS_CLUB_FACE_SYSTEM_SYSTEM_CARD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/front/shared/watchbook/watchbook.h"

enum {
    SYSTEM_CARD_NOT_KNOWN = -1,
    SYSTEM_CARD_DAYS = 7,
    SYSTEM_CARD_PARTS = 6,
    SYSTEM_CARD_SLOWEST = 10,
    SYSTEM_CARD_SERVICES = 4,
    SYSTEM_CARD_TABLES = 10,
    SYSTEM_CARD_ID_BYTES = 32,
    SYSTEM_CARD_SHAPE = 1
};

typedef enum system_card_part {
    SYSTEM_CARD_OWN = 0,
    SYSTEM_CARD_DISK,
    SYSTEM_CARD_SENDING,
    SYSTEM_CARD_QUEUE,
    SYSTEM_CARD_SERVICE,
    SYSTEM_CARD_ASLEEP
} system_card_part;

typedef enum system_card_answer {
    SYSTEM_CARD_UNKNOWN = 0,
    SYSTEM_CARD_NOT_YET,
    SYSTEM_CARD_ANSWERED,
    SYSTEM_CARD_REFUSED,
    SYSTEM_CARD_LATE
} system_card_answer;

typedef struct system_card_day {
    int32_t day;
    bool whole;
    uint8_t reserved[3];
    int64_t count;
    int64_t most_us;
    int64_t grown_bytes;
} system_card_day;

typedef struct system_card_slow {
    core_str_t name;
    core_str_t title;
    int64_t count;
    int64_t worst_us;
    uint8_t kind;
    uint8_t reserved[7];
} system_card_slow;

typedef struct system_card_service {
    int64_t answered_utc;
    int64_t silent_s;
    system_card_answer answer;
    uint32_t reserved;
} system_card_service;

typedef struct system_card_table {
    core_str_t name;
    uint32_t used;
    uint32_t places;
    int32_t percent;
    uint32_t reserved;
} system_card_table;

typedef struct system_card_facts {
    const watchbook_state *alarms;
    int64_t since_utc;
    int64_t day_began_utc;
    int64_t unread_day;
    int64_t unread_count;
    int64_t away_ms;
    int64_t away_most_ms;
    int64_t count;
    int64_t failed;
    int64_t left;
    int64_t by_itself;
    int64_t by_itself_failed;
    int64_t typical_us;
    int64_t most_us;
    int64_t parts[SYSTEM_CARD_PARTS];
    int64_t outside_hour_ms;
    int64_t outside_day_ms;
    int64_t outside_worst_ms;
    int64_t file_bytes;
    int64_t grown_bytes;
    int64_t counted_utc;
    system_card_day days[SYSTEM_CARD_DAYS];
    system_card_slow slowest[SYSTEM_CARD_SLOWEST];
    system_card_service services[SYSTEM_CARD_SERVICES];
    system_card_table tables[SYSTEM_CARD_TABLES];
    uint32_t slowest_count;
    uint32_t table_count;
    uint32_t tables_counted;
    uint32_t growth_usual_parts;
    uint32_t growth_begins_parts;
    bool sums_known;
    uint8_t reserved[3];
} system_card_facts;

extern const rows_table system_card_now_table;
extern const rows_table system_card_requests_table;
extern const rows_table system_card_slowest_table;
extern const rows_table system_card_outside_table;
extern const rows_table system_card_room_table;
extern const rows_table system_card_tables_table;

void system_card_now(rows *builder, const system_card_facts *facts);
void system_card_requests(rows *builder, const system_card_facts *facts);
void system_card_slowest(rows *builder, const system_card_facts *facts);
void system_card_outside(rows *builder, const system_card_facts *facts);
void system_card_room(rows *builder, const system_card_facts *facts);
void system_card_tables(rows *builder, const system_card_facts *facts);
__attribute__((warn_unused_result)) const char *system_card_thing(core_str_t name);

#endif

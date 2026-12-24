#ifndef LIB_MOD_NOTICE_CATALOG_NOTICE_CATALOG_H
#define LIB_MOD_NOTICE_CATALOG_NOTICE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    NOTICE_SUBJECT_BYTES = 16,
    NOTICE_TITLE_MOST = 96,
    NOTICE_WORDS_MOST = 480,
    NOTICE_CHOICES_MOST = 5,
    NOTICE_CHOICE_MOST = 80,
    NOTICE_CHOICES_BYTES_MOST = NOTICE_CHOICES_MOST * (NOTICE_CHOICE_MOST + 1),
    NOTICE_NOTE_MOST = 2000
};

enum {
    NOTICE_SEAL_ADDS = 28,
    NOTICE_SEAL_ROOM = 40,
    NOTICE_TITLE_HELD_MOST = NOTICE_TITLE_MOST + NOTICE_SEAL_ROOM,
    NOTICE_WORDS_HELD_MOST = NOTICE_WORDS_MOST + NOTICE_SEAL_ROOM,
    NOTICE_NOTE_HELD_MOST = NOTICE_NOTE_MOST + NOTICE_SEAL_ROOM,
    NOTICE_TAIL_MOST = 1104
};

enum {
    NOTICE_SYSTEM_MOST = 16,
    NOTICE_SEND_TIMES = 3,
    NOTICE_MINUTE_LAST = 1439,
    NOTICE_REPORT_ROWS_MOST = 240,
    NOTICE_SECTIONS = 8
};

enum {
    NOTICE_FACT_WAITS = 1,
    NOTICE_FACT_USERS_HURT = 2,
    NOTICE_FACT_STANDS_STILL = 4,
    NOTICE_FACT_UNTIL_NOT_KNOWN = 8,
    NOTICE_FACT_HOLDS_UP_NOT_KNOWN = 16,
    NOTICE_FACTS_ALL = 31
};

enum { NOTICE_STATE_NOT_KNOWN = 0, NOTICE_STATE_LIVE = 1, NOTICE_STATE_COPY = 2 };

enum { NOTICE_NOW = 1, NOTICE_FOR_YOU = 2, NOTICE_NEWS = 3 };

enum { NOTICE_STEP_AGENT = 1, NOTICE_STEP_LEAD = 2, NOTICE_STEP_OWNERS = 3, NOTICE_STEP_PERSON = 4 };

enum { NOTICE_WAY_NONE = 0, NOTICE_WAY_OWN = 1, NOTICE_WAY_TOUCH = 2, NOTICE_WAY_LEAD = 3, NOTICE_WAY_SILENCE = 4 };

enum { NOTICE_HOW_OVER = 1, NOTICE_HOW_ANSWERED = 2, NOTICE_HOW_SILENCE = 3, NOTICE_HOW_OLD = 4 };

enum {
    NOTICE_REQUEST_RAISE = 1,
    NOTICE_REQUEST_OVER = 2,
    NOTICE_REQUEST_ANSWER = 3,
    NOTICE_REQUEST_LATER = 4,
    NOTICE_REQUEST_HABITS = 5,
    NOTICE_REQUEST_REPAIRED = 6,
    NOTICE_REQUEST_LOOK = 7,
    NOTICE_REQUEST_MISTAKEN = 8
};

enum {
    NOTICE_REASON_KIND = 1,
    NOTICE_REASON_TEXT = 2,
    NOTICE_REASON_PROPOSAL = 3,
    NOTICE_REASON_FULL = 4,
    NOTICE_REASON_NO_ENTRY = 5,
    NOTICE_REASON_ALREADY_ANSWERED = 6,
    NOTICE_REASON_OTHER_CHANGE = 7,
    NOTICE_REASON_WAITS_FOR_PERSON = 8,
    NOTICE_REASON_NOT_YOURS = 9,
    NOTICE_REASON_ELSEWHERE = 10,
    NOTICE_REASON_CHOICE = 11,
    NOTICE_REASON_NEEDS_TOUCH = 12,
    NOTICE_REASON_TIME = 13,
    NOTICE_REASON_PEOPLE = 14,
    NOTICE_REASON_NOT_HELD = 15,
    NOTICE_REASON_FIELDS = 16
};

enum { NOTICE_LOOK_BEGINS = 1, NOTICE_LOOK_ENDS = 2 };

enum { NOTICE_LOOK_ENTRY = 1, NOTICE_LOOK_REPORT = 2 };

enum { NOTICE_SENT_ARRIVED = 1, NOTICE_SENT_NOT_SENT = 2, NOTICE_SENT_UNSURE = 3 };

enum { NOTICE_OF_MACHINE = 1, NOTICE_OF_ACCOUNT = 2 };

enum { NOTICE_IN_THOUSANDTHS = 1, NOTICE_IN_PROCESSOR_SECONDS = 2, NOTICE_IN_TOKENS = 3 };

enum { NOTICE_REPORT_MORNING = 1, NOTICE_REPORT_AWAY = 2 };

enum {
    NOTICE_SECTION_NEEDS_YOU = 1,
    NOTICE_SECTION_READY = 2,
    NOTICE_SECTION_LIVE = 3,
    NOTICE_SECTION_FAILED = 4,
    NOTICE_SECTION_DECIDED = 5,
    NOTICE_SECTION_FINDS = 6,
    NOTICE_SECTION_FIGURES = 7,
    NOTICE_SECTION_PLAN = 8
};

typedef struct notice_raise {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t source;
    uint64_t opens_number;
    uint32_t person;
    uint32_t place;
    uint32_t until_s;
    uint32_t holds_up;
    uint32_t project;
    uint32_t text_person;
    uint16_t kind;
    uint16_t title_bytes;
    uint16_t words_bytes;
    uint16_t choices_bytes;
    uint8_t source_system;
    uint8_t opens;
    uint8_t facts;
    uint8_t choices;
    uint8_t proposal;
    uint8_t can_undo;
    uint8_t text_seal;
    uint8_t state;
    uint8_t words_seal;
    uint8_t spare_bytes[3];
    uint32_t spare;
} notice_raise;

typedef struct notice_over {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t source;
    uint32_t person;
    uint16_t kind;
    uint8_t source_system;
    uint8_t how;
} notice_over;

typedef struct notice_answer {
    uint64_t number;
    uint64_t act;
    uint32_t person;
    uint16_t change;
    uint16_t note_bytes;
    uint8_t choice;
    uint8_t way;
    uint8_t text_seal;
    uint8_t spare_byte;
    uint32_t spare;
} notice_answer;

typedef struct notice_later {
    uint64_t number;
    uint32_t person;
    uint32_t until_s;
} notice_later;

typedef struct notice_habits {
    uint32_t person;
    uint16_t night_from;
    uint16_t night_to;
    uint16_t send_at[NOTICE_SEND_TIMES];
    uint16_t report_at;
    uint8_t sounds;
    uint8_t spare[7];
} notice_habits;

typedef struct notice_repaired {
    uint32_t person;
    uint16_t kind;
    uint8_t way;
    uint8_t spare_byte;
    uint64_t act;
} notice_repaired;

typedef struct notice_kept {
    uint64_t number;
    uint32_t since_s;
    uint16_t change;
    uint8_t level;
    uint8_t step;
    notice_raise raise;
} notice_kept;

typedef struct notice_closed {
    uint64_t number;
    uint64_t source;
    uint32_t person;
    uint8_t source_system;
    uint8_t how;
    uint8_t spare[2];
} notice_closed;

typedef struct notice_refused {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t number;
    uint16_t kind;
    uint16_t change;
    uint8_t request;
    uint8_t reason;
    uint8_t spare[2];
} notice_refused;

typedef struct notice_answered {
    uint64_t number;
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t source;
    uint64_t opens_number;
    uint64_t act;
    uint32_t person;
    uint16_t kind;
    uint16_t change;
    uint16_t note_bytes;
    uint8_t source_system;
    uint8_t opens;
    uint8_t choice;
    uint8_t way;
    uint8_t text_seal;
    uint8_t spare;
} notice_answered;

typedef struct notice_look {
    uint64_t number;
    uint32_t person;
    uint8_t sign;
    uint8_t what;
    uint8_t spare[2];
} notice_look;

typedef struct notice_handed {
    uint64_t number;
    uint64_t to_whom;
    uint32_t until_s;
    uint16_t kind;
    uint16_t change;
    uint8_t step;
    uint8_t spare[7];
} notice_handed;

typedef struct notice_mistaken {
    uint64_t number;
    uint32_t person;
    uint16_t change;
    uint8_t spare[2];
} notice_mistaken;

typedef struct notice_send_wanted {
    uint64_t message;
    uint32_t person;
    uint32_t count;
    uint8_t level;
    uint8_t sound;
    uint8_t spare[6];
} notice_send_wanted;

typedef struct notice_sent {
    uint64_t message;
    uint32_t person;
    uint32_t count;
    uint8_t result;
    uint8_t spare[7];
} notice_sent;

typedef struct notice_figures {
    uint64_t number;
    uint64_t had;
    uint64_t used;
    uint64_t goal;
    uint32_t day;
    uint16_t missing_minutes;
    uint8_t what;
    uint8_t unit;
    uint8_t spare[8];
} notice_figures;

typedef struct notice_report_row {
    uint32_t entry;
    uint16_t change;
    uint8_t section;
    uint8_t spare;
} notice_report_row;

typedef struct notice_report_made {
    uint32_t person;
    uint32_t from_s;
    uint32_t until_s;
    uint8_t count;
    uint8_t sort;
    uint8_t spare[2];
    uint16_t section_counts[NOTICE_SECTIONS];
} notice_report_made;

typedef struct notice_day_spent {
    uint32_t day;
    uint32_t person;
    uint32_t seconds;
    uint32_t decisions;
    uint8_t spare[8];
} notice_day_spent;

typedef struct notice_kind_held {
    uint32_t day;
    uint32_t person;
    uint32_t entries;
    uint32_t false_alarms;
    uint16_t kind;
    uint8_t held;
    uint8_t way;
    uint8_t spare[4];
} notice_kind_held;

_Static_assert(sizeof(notice_raise) == 80, "notice_raise is 80 bytes");
_Static_assert(sizeof(notice_over) == 32, "notice_over is 32 bytes");
_Static_assert(sizeof(notice_answer) == 32, "notice_answer is 32 bytes");
_Static_assert(sizeof(notice_later) == 16, "notice_later is 16 bytes");
_Static_assert(sizeof(notice_habits) == 24, "notice_habits is 24 bytes");
_Static_assert(sizeof(notice_repaired) == 16, "notice_repaired is 16 bytes");
_Static_assert(sizeof(notice_kept) == 96, "notice_kept is 96 bytes");
_Static_assert(sizeof(notice_closed) == 24, "notice_closed is 24 bytes");
_Static_assert(sizeof(notice_refused) == 32, "notice_refused is 32 bytes");
_Static_assert(sizeof(notice_answered) == 64, "notice_answered is 64 bytes");
_Static_assert(sizeof(notice_look) == 16, "notice_look is 16 bytes");
_Static_assert(sizeof(notice_handed) == 32, "notice_handed is 32 bytes");
_Static_assert(sizeof(notice_mistaken) == 16, "notice_mistaken is 16 bytes");
_Static_assert(sizeof(notice_send_wanted) == 24, "notice_send_wanted is 24 bytes");
_Static_assert(sizeof(notice_sent) == 24, "notice_sent is 24 bytes");
_Static_assert(sizeof(notice_figures) == 48, "notice_figures is 48 bytes");
_Static_assert(sizeof(notice_report_made) == 32, "notice_report_made is 32 bytes");
_Static_assert(sizeof(notice_day_spent) == 24, "notice_day_spent is 24 bytes");
_Static_assert(sizeof(notice_kind_held) == 24, "notice_kind_held is 24 bytes");
_Static_assert(sizeof(notice_report_row) == 8, "notice_report_row is 8 bytes");
_Static_assert(NOTICE_TITLE_HELD_MOST + NOTICE_WORDS_HELD_MOST + NOTICE_CHOICES_BYTES_MOST <= NOTICE_TAIL_MOST,
               "the longest title and words fit, each with its seal");

extern const ev_entry notice_raise_entry;
extern const ev_entry notice_over_entry;
extern const ev_entry notice_answer_entry;
extern const ev_entry notice_later_entry;
extern const ev_entry notice_habits_entry;
extern const ev_entry notice_repaired_entry;
extern const ev_entry notice_kept_entry;
extern const ev_entry notice_closed_entry;
extern const ev_entry notice_refused_entry;
extern const ev_entry notice_answered_entry;
extern const ev_entry notice_look_entry;
extern const ev_entry notice_handed_entry;
extern const ev_entry notice_mistaken_entry;
extern const ev_entry notice_send_wanted_entry;
extern const ev_entry notice_sent_entry;
extern const ev_entry notice_figures_entry;
extern const ev_entry notice_report_made_entry;
extern const ev_entry notice_day_spent_entry;
extern const ev_entry notice_kind_held_entry;
extern const ev_catalog notice_library;

#endif

#ifndef SYSTEMS_FACTORY_CREW_TALK_CATALOG_CREW_TALK_RECORDS_H
#define SYSTEMS_FACTORY_CREW_TALK_CATALOG_CREW_TALK_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CREW_TALK_TEXT_MOST = 4096, CREW_TALK_CHOICES_LEAST = 2, CREW_TALK_CHOICES_MOST = 4 };

enum { CREW_TALK_PLAIN_TEXT = 0, CREW_TALK_SEAL_MOST = 255 };

enum {
    CREW_TALK_INTERFACE = 1,
    CREW_TALK_FINDING = 2,
    CREW_TALK_QUESTION = 3,
    CREW_TALK_ANSWER = 4,
    CREW_TALK_HANDOVER = 5
};

enum { CREW_TALK_UNDO_NOT_ASKED = 0, CREW_TALK_UNDO_YES = 1, CREW_TALK_UNDO_NO = 2 };

enum { CREW_TALK_TOO_MANY = 1, CREW_TALK_LIST_FULL = 2, CREW_TALK_NOT_WHOLE = 3, CREW_TALK_NOT_ASKED = 4 };

enum { CREW_TALK_WITH_ANSWER = 1, CREW_TALK_BEHIND_PROGRAM = 2, CREW_TALK_WITH_BRIEF = 3 };

enum { CREW_TALK_BY_PERSON = 1, CREW_TALK_BY_LEAD = 2, CREW_TALK_BY_AGENT = 3, CREW_TALK_BY_DEFAULT = 4 };

enum { CREW_WAIT_FOR_MESSAGE = 1, CREW_WAIT_FOR_ANSWER = 2, CREW_WAIT_FOR_LANDING = 3, CREW_WAIT_FOR_LIMIT = 4 };

enum { CREW_WAIT_HAPPENED = 1, CREW_WAIT_STILL = 2, CREW_WAIT_REST = 3, CREW_WAIT_HALTED = 4, CREW_WAIT_GONE = 5 };

enum { CREW_TOOL_DONE = 1, CREW_TOOL_REFUSED = 2, CREW_TOOL_NO_ANSWER = 3, CREW_TOOL_NOT_ALLOWED = 4 };

typedef struct crew_talk_said {
    uint64_t from_run;
    uint64_t item;
    uint64_t goal;
    uint64_t about;
    int64_t until_us;
    uint16_t text_bytes;
    uint8_t kind;
    uint8_t choices;
    uint8_t default_choice;
    uint8_t can_undo;
    uint8_t reserved[2];
} crew_talk_said;

typedef struct crew_talk_refused {
    uint64_t from_run;
    uint64_t said;
    uint8_t reason;
    uint8_t reserved[7];
} crew_talk_refused;

typedef struct crew_talk_given {
    uint64_t said;
    uint64_t run;
    uint8_t how;
    uint8_t reserved[7];
} crew_talk_given;

typedef struct crew_talk_answered {
    uint64_t said;
    uint64_t author;
    uint16_t text_bytes;
    uint8_t by_whom;
    uint8_t choice;
    uint8_t text_seal;
    uint8_t reserved[3];
} crew_talk_answered;

typedef struct crew_wait_asked {
    uint64_t run;
    uint64_t key;
    uint64_t about;
    uint32_t warm_s;
    uint32_t context_tokens;
    uint8_t what;
    uint8_t reserved[7];
} crew_wait_asked;

typedef struct crew_wait_over {
    uint64_t run;
    uint64_t key;
    uint64_t result;
    uint8_t why;
    uint8_t reserved[7];
} crew_wait_over;

typedef struct crew_tool_called {
    uint64_t run;
    uint64_t step;
    uint32_t call_bytes;
    uint16_t tool;
    uint8_t result;
    uint8_t reserved;
} crew_tool_called;

_Static_assert(sizeof(crew_talk_said) == 48, "crew_talk_said is 48 bytes");
_Static_assert(offsetof(crew_talk_said, from_run) == 0, "crew_talk_said.from_run is at 0");
_Static_assert(offsetof(crew_talk_said, item) == 8, "crew_talk_said.item is at 8");
_Static_assert(offsetof(crew_talk_said, goal) == 16, "crew_talk_said.goal is at 16");
_Static_assert(offsetof(crew_talk_said, about) == 24, "crew_talk_said.about is at 24");
_Static_assert(offsetof(crew_talk_said, until_us) == 32, "crew_talk_said.until_us is at 32");
_Static_assert(offsetof(crew_talk_said, text_bytes) == 40, "crew_talk_said.text_bytes is at 40");
_Static_assert(offsetof(crew_talk_said, kind) == 42, "crew_talk_said.kind is at 42");
_Static_assert(offsetof(crew_talk_said, choices) == 43, "crew_talk_said.choices is at 43");
_Static_assert(offsetof(crew_talk_said, default_choice) == 44, "crew_talk_said.default_choice is at 44");
_Static_assert(offsetof(crew_talk_said, can_undo) == 45, "crew_talk_said.can_undo is at 45");
_Static_assert(offsetof(crew_talk_said, reserved) == 46, "crew_talk_said.reserved is at 46");

_Static_assert(sizeof(crew_talk_refused) == 24, "crew_talk_refused is 24 bytes");
_Static_assert(offsetof(crew_talk_refused, from_run) == 0, "crew_talk_refused.from_run is at 0");
_Static_assert(offsetof(crew_talk_refused, said) == 8, "crew_talk_refused.said is at 8");
_Static_assert(offsetof(crew_talk_refused, reason) == 16, "crew_talk_refused.reason is at 16");
_Static_assert(offsetof(crew_talk_refused, reserved) == 17, "crew_talk_refused.reserved is at 17");

_Static_assert(sizeof(crew_talk_given) == 24, "crew_talk_given is 24 bytes");
_Static_assert(offsetof(crew_talk_given, said) == 0, "crew_talk_given.said is at 0");
_Static_assert(offsetof(crew_talk_given, run) == 8, "crew_talk_given.run is at 8");
_Static_assert(offsetof(crew_talk_given, how) == 16, "crew_talk_given.how is at 16");
_Static_assert(offsetof(crew_talk_given, reserved) == 17, "crew_talk_given.reserved is at 17");

_Static_assert(sizeof(crew_talk_answered) == 24, "crew_talk_answered is 24 bytes");
_Static_assert(offsetof(crew_talk_answered, said) == 0, "crew_talk_answered.said is at 0");
_Static_assert(offsetof(crew_talk_answered, author) == 8, "crew_talk_answered.author is at 8");
_Static_assert(offsetof(crew_talk_answered, text_bytes) == 16, "crew_talk_answered.text_bytes is at 16");
_Static_assert(offsetof(crew_talk_answered, by_whom) == 18, "crew_talk_answered.by_whom is at 18");
_Static_assert(offsetof(crew_talk_answered, choice) == 19, "crew_talk_answered.choice is at 19");
_Static_assert(offsetof(crew_talk_answered, text_seal) == 20, "crew_talk_answered.text_seal is at 20");
_Static_assert(offsetof(crew_talk_answered, reserved) == 21, "crew_talk_answered.reserved is at 21");

_Static_assert(sizeof(crew_wait_asked) == 40, "crew_wait_asked is 40 bytes");
_Static_assert(offsetof(crew_wait_asked, run) == 0, "crew_wait_asked.run is at 0");
_Static_assert(offsetof(crew_wait_asked, key) == 8, "crew_wait_asked.key is at 8");
_Static_assert(offsetof(crew_wait_asked, about) == 16, "crew_wait_asked.about is at 16");
_Static_assert(offsetof(crew_wait_asked, warm_s) == 24, "crew_wait_asked.warm_s is at 24");
_Static_assert(offsetof(crew_wait_asked, context_tokens) == 28, "crew_wait_asked.context_tokens is at 28");
_Static_assert(offsetof(crew_wait_asked, what) == 32, "crew_wait_asked.what is at 32");
_Static_assert(offsetof(crew_wait_asked, reserved) == 33, "crew_wait_asked.reserved is at 33");

_Static_assert(sizeof(crew_wait_over) == 32, "crew_wait_over is 32 bytes");
_Static_assert(offsetof(crew_wait_over, run) == 0, "crew_wait_over.run is at 0");
_Static_assert(offsetof(crew_wait_over, key) == 8, "crew_wait_over.key is at 8");
_Static_assert(offsetof(crew_wait_over, result) == 16, "crew_wait_over.result is at 16");
_Static_assert(offsetof(crew_wait_over, why) == 24, "crew_wait_over.why is at 24");
_Static_assert(offsetof(crew_wait_over, reserved) == 25, "crew_wait_over.reserved is at 25");

_Static_assert(sizeof(crew_tool_called) == 24, "crew_tool_called is 24 bytes");
_Static_assert(offsetof(crew_tool_called, run) == 0, "crew_tool_called.run is at 0");
_Static_assert(offsetof(crew_tool_called, step) == 8, "crew_tool_called.step is at 8");
_Static_assert(offsetof(crew_tool_called, call_bytes) == 16, "crew_tool_called.call_bytes is at 16");
_Static_assert(offsetof(crew_tool_called, tool) == 20, "crew_tool_called.tool is at 20");
_Static_assert(offsetof(crew_tool_called, result) == 22, "crew_tool_called.result is at 22");
_Static_assert(offsetof(crew_tool_called, reserved) == 23, "crew_tool_called.reserved is at 23");

extern const ev_entry crew_talk_said_entry;
extern const ev_entry crew_talk_refused_entry;
extern const ev_entry crew_talk_given_entry;
extern const ev_entry crew_talk_answered_entry;
extern const ev_entry crew_wait_asked_entry;
extern const ev_entry crew_wait_over_entry;
extern const ev_entry crew_tool_called_entry;

#endif

#ifndef LIB_MOD_PROJECT_CATALOG_PROJECT_CATALOG_H
#define LIB_MOD_PROJECT_CATALOG_PROJECT_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PROJECT_DIGEST_BYTES = 32,
    PROJECT_NAME_MOST = 48,
    PROJECT_REPOSITORY_LEAST = 3,
    PROJECT_REPOSITORY_MOST = 140,
    PROJECT_BRANCH_MOST = 100,
    PROJECT_LABEL_MOST = 48,
    PROJECT_NOTE_MOST = 200,
    PROJECT_TAIL_MOST = 1024,
    PROJECT_SET_BYTES = 80,
    PROJECT_HELD_BYTES = 48
};

enum { PROJECT_OPEN = 1, PROJECT_CLOSED = 2 };

enum { PROJECT_STARTS_NOBODY = 1, PROJECT_STARTS_SCRIPT = 2, PROJECT_STARTS_ITEMS = 3 };

enum { PROJECT_RELEASE_NONE = 1, PROJECT_RELEASE_CLUB = 2, PROJECT_RELEASE_FACTORY = 3 };

enum { PROJECT_FORGE_GITHUB = 1 };

enum { PROJECT_HOLDS = 1, PROJECT_LIFTS = 2 };

enum { PROJECT_BY_PERSON = 1, PROJECT_BY_RELEASE = 2, PROJECT_BY_LOOP = 3, PROJECT_BY_LIMIT = 4 };

enum { PROJECT_RUNS_NOT_SAID = 0, PROJECT_RUNS_GO_ON = 1, PROJECT_RUNS_STOP = 2 };

enum { PROJECT_WRITER_NOT_SAID = 0, PROJECT_WRITER_PERSON = 1, PROJECT_WRITER_AGENT = 2, PROJECT_WRITER_PROGRAM = 3 };

enum { PROJECT_DIGEST_FORM = 1 };

typedef struct project_set {
    uint8_t digest[PROJECT_DIGEST_BYTES];
    uint64_t question;
    uint64_t spare_long;
    uint32_t project;
    uint32_t version;
    uint32_t set_by;
    uint32_t spare_number;
    uint16_t name_bytes;
    uint16_t repository_bytes;
    uint16_t branch_bytes;
    uint16_t label_bytes;
    uint16_t spare_text_bytes;
    uint16_t digest_form;
    uint8_t state;
    uint8_t starts;
    uint8_t release;
    uint8_t forge;
} project_set;

typedef struct project_held {
    uint64_t question;
    uint64_t reference;
    uint64_t spare_long;
    uint32_t project;
    uint32_t person;
    uint32_t spare_number;
    uint16_t note_bytes;
    uint16_t spare_code;
    uint8_t act;
    uint8_t holder;
    uint8_t runs;
    uint8_t writer;
    uint32_t spare_count;
} project_held;

_Static_assert(sizeof(project_set) == PROJECT_SET_BYTES, "project_set is 80 bytes");
_Static_assert(offsetof(project_set, question) == 32, "project_set.question is at 32");
_Static_assert(offsetof(project_set, spare_long) == 40, "project_set.spare_long is at 40");
_Static_assert(offsetof(project_set, project) == 48, "project_set.project is at 48");
_Static_assert(offsetof(project_set, version) == 52, "project_set.version is at 52");
_Static_assert(offsetof(project_set, set_by) == 56, "project_set.set_by is at 56");
_Static_assert(offsetof(project_set, spare_number) == 60, "project_set.spare_number is at 60");
_Static_assert(offsetof(project_set, name_bytes) == 64, "project_set.name_bytes is at 64");
_Static_assert(offsetof(project_set, repository_bytes) == 66, "project_set.repository_bytes is at 66");
_Static_assert(offsetof(project_set, branch_bytes) == 68, "project_set.branch_bytes is at 68");
_Static_assert(offsetof(project_set, label_bytes) == 70, "project_set.label_bytes is at 70");
_Static_assert(offsetof(project_set, spare_text_bytes) == 72, "project_set.spare_text_bytes is at 72");
_Static_assert(offsetof(project_set, digest_form) == 74, "project_set.digest_form is at 74");
_Static_assert(offsetof(project_set, state) == 76, "project_set.state is at 76");
_Static_assert(offsetof(project_set, starts) == 77, "project_set.starts is at 77");
_Static_assert(offsetof(project_set, release) == 78, "project_set.release is at 78");
_Static_assert(offsetof(project_set, forge) == 79, "project_set.forge is at 79");
_Static_assert(sizeof(project_held) == PROJECT_HELD_BYTES, "project_held is 48 bytes");
_Static_assert(offsetof(project_held, reference) == 8, "project_held.reference is at 8");
_Static_assert(offsetof(project_held, spare_long) == 16, "project_held.spare_long is at 16");
_Static_assert(offsetof(project_held, project) == 24, "project_held.project is at 24");
_Static_assert(offsetof(project_held, person) == 28, "project_held.person is at 28");
_Static_assert(offsetof(project_held, spare_number) == 32, "project_held.spare_number is at 32");
_Static_assert(offsetof(project_held, note_bytes) == 36, "project_held.note_bytes is at 36");
_Static_assert(offsetof(project_held, spare_code) == 38, "project_held.spare_code is at 38");
_Static_assert(offsetof(project_held, act) == 40, "project_held.act is at 40");
_Static_assert(offsetof(project_held, holder) == 41, "project_held.holder is at 41");
_Static_assert(offsetof(project_held, runs) == 42, "project_held.runs is at 42");
_Static_assert(offsetof(project_held, writer) == 43, "project_held.writer is at 43");
_Static_assert(offsetof(project_held, spare_count) == 44, "project_held.spare_count is at 44");

extern const ev_entry project_set_entry;
extern const ev_entry project_held_entry;
extern const ev_catalog project_library;

#endif

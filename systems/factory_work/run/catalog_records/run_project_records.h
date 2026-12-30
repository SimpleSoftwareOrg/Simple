#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_PROJECT_RECORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_PROJECT_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum { RUN_PROJECT_ASKED_BYTES = 80, RUN_PROJECT_SET_BYTES = 64, RUN_READ_OVER_BYTES = 224, RUN_READ_HASH_BYTES = 32 };

enum { RUN_PROJECT_FIRST = 1 };

enum { RUN_ROLE_BUILDING = 1, RUN_ROLE_READING = 2 };

enum {
    RUN_PROGRAM_OF_SETTINGS = 0,
    RUN_PROGRAM_CLAUDE_CODE = 1,
    RUN_PROGRAM_ANTIGRAVITY = 2,
    RUN_PROGRAM_OPENCODE = 3,
    RUN_PROGRAM_MOST = 32
};

enum { RUN_STARTER_UNKNOWN = 0, RUN_STARTER_PERSON = 1, RUN_STARTER_SCRIPT = 2, RUN_STARTER_ITEM = 3 };

enum { RUN_READ_YES = 1, RUN_READ_MUST_FIX = 2, RUN_READ_NO_ANSWER = 3 };

enum { RUN_READ_COMMIT_SHORT = 20, RUN_READ_COMMIT_LONG = 32, RUN_READER_FIRST = 1, RUN_READER_SECOND = 2 };

typedef struct run_project_asked {
    uint64_t call_seq;
    uint64_t item;
    uint64_t read_run;
    uint64_t step_seq;
    uint32_t step_cluster;
    uint32_t step_epoch;
    uint32_t project;
    uint32_t version;
    uint32_t issue;
    uint32_t person;
    uint32_t wall_limit_ms;
    uint32_t spare_number;
    uint16_t steps;
    uint8_t given;
    uint8_t source;
    uint8_t role;
    uint8_t program;
    uint8_t starter;
    uint8_t spare_code;
    uint64_t spare_long;
} run_project_asked;

typedef struct run_project_set {
    uint64_t run_id;
    uint64_t item;
    uint64_t read_run;
    uint64_t step_seq;
    uint32_t step_cluster;
    uint32_t step_epoch;
    uint32_t project;
    uint32_t version;
    uint32_t person;
    uint32_t spare_number;
    uint8_t role;
    uint8_t program;
    uint8_t starter;
    uint8_t spare_code;
    uint32_t spare_count;
} run_project_set;

typedef struct run_read_over {
    uint64_t run_id;
    uint64_t read_run;
    uint64_t item;
    uint64_t step_seq;
    uint32_t step_cluster;
    uint32_t step_epoch;
    uint32_t project;
    uint32_t person;
    uint32_t text_bytes;
    uint16_t must_fix;
    uint16_t notes;
    uint8_t base[RUN_READ_COMMIT_LONG];
    uint8_t head[RUN_READ_COMMIT_LONG];
    uint8_t patch[RUN_READ_HASH_BYTES];
    uint8_t text[RUN_READ_HASH_BYTES];
    uint8_t rules[RUN_READ_HASH_BYTES];
    uint8_t verdict;
    uint8_t commit_bytes;
    uint8_t program;
    uint8_t reader;
    uint32_t spare_number;
} run_read_over;

_Static_assert(sizeof(run_project_asked) == RUN_PROJECT_ASKED_BYTES, "run.project.asked is 80 bytes");
_Static_assert(offsetof(run_project_asked, project) == 40, "run.project.asked.project at 40");
_Static_assert(offsetof(run_project_asked, steps) == 64, "run.project.asked.steps at 64");
_Static_assert(offsetof(run_project_asked, spare_long) == 72, "run.project.asked.spare_long at 72");
_Static_assert(sizeof(run_project_set) == RUN_PROJECT_SET_BYTES, "run.project.set is 64 bytes");
_Static_assert(offsetof(run_project_set, project) == 40, "run.project.set.project at 40");
_Static_assert(offsetof(run_project_set, role) == 56, "run.project.set.role at 56");
_Static_assert(sizeof(run_read_over) == RUN_READ_OVER_BYTES, "run.read_over is 224 bytes");
_Static_assert(offsetof(run_read_over, base) == 56, "run.read_over.base at 56");
_Static_assert(offsetof(run_read_over, verdict) == 216, "run.read_over.verdict at 216");

#endif

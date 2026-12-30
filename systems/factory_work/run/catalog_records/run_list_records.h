#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_LIST_RECORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_LIST_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum { RUN_LIST_ASKED_BYTES = 16, RUN_PROJECT_ISSUES_BYTES = 40, RUN_PROJECT_ISSUES_TEXT_MAX = 8192, RUN_PROJECT_ISSUES_RESERVED = 6 };

enum { RUN_PROJECT_ISSUES_COUNT_MAX = RUN_PROJECT_ISSUES_TEXT_MAX / 4 };

enum { RUN_LIST_CHECK_BYTES = 48, RUN_LIST_CHECK_HASH_BYTES = 32, RUN_LIST_CHECK_LENGTH_MAX = 1048576 };

enum { RUN_LIST_READ = 1, RUN_LIST_FAILED = 2 };

typedef struct run_list_asked {
    uint64_t spare_long;
    uint32_t project;
    uint32_t spare_number;
} run_list_asked;

typedef struct run_project_issues {
    uint64_t step_id;
    uint64_t spare_long;
    uint32_t project;
    uint32_t count;
    uint32_t text_bytes;
    uint32_t spare_number;
    uint8_t state;
    uint8_t reason;
    uint8_t reserved[RUN_PROJECT_ISSUES_RESERVED];
} run_project_issues;

typedef struct run_list_check {
    uint64_t step_id;
    uint32_t length;
    uint32_t spare_number;
    uint8_t hash[RUN_LIST_CHECK_HASH_BYTES];
} run_list_check;

_Static_assert(sizeof(run_list_asked) == RUN_LIST_ASKED_BYTES, "run.list.asked is 16 bytes");
_Static_assert(offsetof(run_list_asked, project) == 8, "run.list.asked.project at 8");
_Static_assert(sizeof(run_project_issues) == RUN_PROJECT_ISSUES_BYTES, "run.project.issues is 40 bytes");
_Static_assert(offsetof(run_project_issues, project) == 16, "run.project.issues.project at 16");
_Static_assert(offsetof(run_project_issues, text_bytes) == 24, "run.project.issues.text_bytes at 24");
_Static_assert(offsetof(run_project_issues, state) == 32, "run.project.issues.state at 32");
_Static_assert(sizeof(run_list_check) == RUN_LIST_CHECK_BYTES, "run.list.check is 48 bytes");
_Static_assert(offsetof(run_list_check, hash) == 16, "run.list.check.hash at 16");

#endif

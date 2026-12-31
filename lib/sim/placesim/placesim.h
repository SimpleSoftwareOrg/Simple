#ifndef LIB_SIM_PLACESIM_PLACESIM_H
#define LIB_SIM_PLACESIM_PLACESIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/accountroom/accountroom.h"
#include "lib/ds/demand/demand.h"
#include "lib/ds/placerule/placerule.h"

enum {
    PLACESIM_MACHINES = 24,
    PLACESIM_JOBS = 65536,
    PLACESIM_SHORT_MS = 60000,
    PLACESIM_CORES_LEAST_MILLI = 1000,
    PLACESIM_SPEED_LEAST_MILLI = 100,
    PLACESIM_SPEED_MOST_MILLI = 100000,
    PLACESIM_SETS = 4096,
    PLACESIM_SESSION_PEAKS = 16,
    PLACESIM_SESSION_ACCOUNTS = ACCOUNTROOM_ACCOUNTS
};

static const uint64_t PLACESIM_LATEST_MS = 281474976710655u;
static const uint64_t PLACESIM_WORK_MOST_MS = 274877906944u;
static const uint64_t PLACESIM_LINK_OPEN = 1000000000000000u;
static const uint32_t PLACESIM_SESSION_NO_PARENT = UINT32_MAX;
static const uint32_t PLACESIM_SESSION_NO_ACCOUNT = UINT32_MAX;

typedef struct placesim_machine {
    demand_claim size;
    uint32_t speed_milli;
    uint32_t held_s;
} placesim_machine;

typedef struct placesim_job {
    uint64_t asked_ms;
    demand truth;
} placesim_job;

typedef enum { PLACESIM_ENDED = 0, PLACESIM_STOPPED_FOR_MEMORY, PLACESIM_STOPPED_FOR_SPACE } placesim_stop;

typedef struct placesim_question {
    uint64_t now_ms;
    uint32_t job;
    uint32_t allowed_memory_kib;
    uint32_t allowed_space_kib;
} placesim_question;

typedef struct placesim_end {
    uint64_t now_ms;
    uint32_t job;
    uint32_t machine;
    placesim_stop stop;
} placesim_end;

typedef struct placesim_prognosis {
    void *context;
    demand (*expect)(void *context, const placesim_question *question);
    void (*ended)(void *context, const placesim_end *end);
} placesim_prognosis;

typedef struct placesim_rule {
    bool (*before)(const placerule_job *left, const placerule_job *right);
    placerule_answer (*place)(const placerule_question *question);
} placesim_rule;

typedef struct placesim_pace {
    uint32_t disk_operations_per_s;
    uint32_t disk_kib_per_s;
    uint32_t link_kib_per_s;
    uint32_t keep_s;
} placesim_pace;

typedef struct placesim_input {
    uint32_t set;
    uint32_t written_kib;
} placesim_input;

typedef struct placesim_choice {
    placerule_question place;
    const uint64_t *missing_bytes;
    const uint64_t *link_bytes_per_s;
    uint64_t input_bytes;
    uint32_t run_ms;
} placesim_choice;

typedef struct placesim_moving {
    const placesim_pace *paces;
    const placesim_input *inputs;
    const uint32_t *set_kib;
    uint32_t set_count;
    placerule_answer (*place)(const placesim_choice *choice);
} placesim_moving;

typedef enum {
    PLACESIM_DIM_NONE = 0,
    PLACESIM_DIM_MEMORY,
    PLACESIM_DIM_SPACE,
    PLACESIM_DIM_PROCESSOR,
    PLACESIM_DIM_DISK,
    PLACESIM_DIM_NETWORK,
    PLACESIM_DIM_ACCOUNT,
    PLACESIM_DIMS
} placesim_dimension;

typedef struct placesim_account {
    accountroom_account room;
    uint64_t fresh_us;
} placesim_account;

typedef struct placesim_session_job {
    uint32_t parent_job;
    uint32_t account;
    uint32_t kind;
    uint32_t safe_peak_kib;
    uint32_t peak_kib;
    uint32_t peak_count;
    uint32_t peak_start_ms;
    uint32_t peak_duration_ms;
    uint32_t peak_period_ms;
    bool is_session;
} placesim_session_job;

typedef struct placesim_sessions {
    const placesim_account *accounts;
    uint32_t account_count;
    const placesim_session_job *jobs;
} placesim_sessions;

typedef struct placesim_session_loads {
    placesim_dimension first_full;
    uint64_t first_full_ms;
    uint64_t wait_counts[PLACESIM_DIMS];
    uint64_t peaks_fired;
    uint64_t peak_above_size;
    uint64_t session_ended;
    uint64_t session_total_ms;
    uint64_t session_stuck;
} placesim_session_loads;

typedef struct placesim_account_state {
    accountroom_account view;
    accountroom_account check;
    uint64_t reserved_ppm[ACCOUNTROOM_WINDOWS];
    uint64_t reserved_next_ppm[ACCOUNTROOM_WINDOWS];
    uint64_t reserved_later_ppm[ACCOUNTROOM_WINDOWS];
} placesim_account_state;

typedef struct placesim_plan {
    const placesim_machine *machines;
    const placesim_job *jobs;
    uint32_t machine_count;
    uint32_t job_count;
    placesim_rule rule;
    placesim_prognosis prognosis;
    const placesim_moving *moving;
    const placesim_sessions *sessions;
} placesim_plan;

typedef struct placesim_result {
    uint64_t mean_ms;
    uint64_t ninety_ms;
    uint64_t ninety_nine_ms;
    uint64_t short_ninety_ms;
    uint64_t longest_wait_ms;
    uint64_t ended;
    uint64_t stopped;
    uint64_t never_fits;
    uint64_t left_waiting;
    uint64_t processor_permille;
    uint64_t booked_above_size;
    uint64_t idle_while_fitting_ms;
} placesim_result;

typedef struct placesim_loads {
    uint64_t disk_lost_ms;
    uint64_t moved_bytes[PLACESIM_MACHINES];
    uint64_t written_bytes[PLACESIM_MACHINES];
} placesim_loads;

typedef enum { PLACESIM_RUNS = 0, PLACESIM_WAITS_FOR_FILES, PLACESIM_BRINGS_FILES, PLACESIM_WAITS_FOR_BUILD } placesim_phase;

typedef enum { PLACESIM_OPERATIONS = 0, PLACESIM_DISK, PLACESIM_LINK, PLACESIM_SHARED } placesim_shared;

typedef struct placesim_kept {
    uint64_t until_ms;
    uint32_t users;
    uint32_t bringer;
    bool here;
} placesim_kept;

typedef struct placesim_state {
    uint64_t left;
    uint64_t files_left;
    uint64_t rate;
    uint64_t until_ms;
    uint64_t answer_ms;
    demand_claim claim;
    uint32_t next;
    uint32_t allowed_memory_kib;
    uint32_t allowed_space_kib;
    uint32_t held_kib;
    uint32_t expected_run_ms;
    uint32_t share;
    uint32_t disk_loss;
    uint32_t burst_kib;
    uint32_t allowed_peak_kib;
    uint32_t machine;
    uint32_t builds_total;
    uint32_t builds_done;
    uint32_t builds_active;
    uint32_t peak_index;
    uint32_t account_speed_milli;
    uint64_t builds_ms;
    uint64_t builds_waiting_ms;
    uint64_t next_peak_ms;
    uint64_t started_ms;
    placesim_phase phase;
    placesim_stop stop;
    bool started;
    bool ended;
    bool peaking;
    bool never_fit;
    bool build_counted;
    bool wait_noted;
    bool account_waits;
    placesim_phase paused_phase;
} placesim_state;

typedef struct placesim_host {
    uint64_t counted_ms;
    uint64_t next_end_ms;
    uint64_t rate;
    uint64_t busy;
    uint64_t busy_permille_ms;
    uint64_t held_kib;
    uint64_t unused_kib;
    uint64_t wanted[PLACESIM_SHARED];
    uint32_t shares[PLACESIM_SHARED];
    uint32_t first;
    uint32_t held_first;
    uint32_t held_last;
    bool idle_while_fitting;
} placesim_host;

typedef struct placesim {
    const placesim_plan *plan;
    placesim_result result;
    placesim_loads loads;
    placesim_session_loads session_loads;
    uint64_t now_ms;
    uint64_t steps;
    uint32_t asked;
    uint32_t waiting_count;
    uint32_t fastest_milli;
    bool accounts_counted;
    uint32_t largest_memory_kib;
    uint32_t largest_space_kib;
    placesim_host hosts[PLACESIM_MACHINES];
    placerule_machine seen[PLACESIM_MACHINES];
    placesim_account_state accounts[PLACESIM_SESSION_ACCOUNTS];
    uint64_t missing_bytes[PLACESIM_MACHINES];
    uint64_t link_bytes_per_s[PLACESIM_MACHINES];
    placesim_kept kept[PLACESIM_MACHINES][PLACESIM_SETS];
    placesim_state jobs[PLACESIM_JOBS];
    placerule_job waiting[PLACESIM_JOBS];
    uint64_t answers[PLACESIM_JOBS];
} placesim;

typedef enum { PLACESIM_OK = 0, PLACESIM_E_MACHINE, PLACESIM_E_JOB } placesim_rc;

__attribute__((warn_unused_result)) placesim_rc placesim_run(placesim *sim, const placesim_plan *plan, placesim_result *result);

#endif

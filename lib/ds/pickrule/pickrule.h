#ifndef LIB_DS_PICKRULE_PICKRULE_H
#define LIB_DS_PICKRULE_PICKRULE_H

#include <stdbool.h>
#include <stdint.h>

enum { PICKRULE_REFUSED_MOST = 16 };

typedef enum { PICKRULE_LOGIN_PLAN = 1, PICKRULE_LOGIN_KEY = 2 } pickrule_login;

typedef enum { PICKRULE_PLAIN = 1, PICKRULE_HARD } pickrule_work;

typedef enum { PICKRULE_CODE_UNKNOWN = 0, PICKRULE_CODE_PRIVATE, PICKRULE_CODE_PUBLIC } pickrule_code;

typedef enum { PICKRULE_UNKNOWN = 0, PICKRULE_NO, PICKRULE_YES } pickrule_word;

typedef enum {
    PICKRULE_CHANGE_UNKNOWN = 0,
    PICKRULE_CHANGE_NEVER,
    PICKRULE_CHANGE_BY_PERSON,
    PICKRULE_CHANGE_BY_ITSELF
} pickrule_change;

typedef enum {
    PICKRULE_PACE_UNKNOWN = 0,
    PICKRULE_PACE_NOW,
    PICKRULE_PACE_STOPPED,
    PICKRULE_PACE_LIMITED,
    PICKRULE_PACE_TOO_FAST,
    PICKRULE_PACE_NO_ROOM
} pickrule_pace;

typedef struct pickrule_account {
    uint64_t number;
    uint64_t owner;
    int64_t reset_us;
    uint64_t forecast_ppm;
    uint32_t goal_ppm;
    uint32_t vendor;
    pickrule_login login;
    pickrule_pace pace;
    bool reset_known;
    bool forecast_known;
    bool for_own_work;
    bool of_factory_owner;
} pickrule_account;

typedef struct pickrule_loan {
    uint64_t account;
    uint64_t person;
    uint64_t goal;
    int64_t until_us;
} pickrule_loan;

typedef struct pickrule_binding {
    uint64_t goal;
    uint64_t account;
    uint32_t vendor;
} pickrule_binding;

typedef struct pickrule_vendor {
    uint32_t number;
    uint32_t own_program;
    pickrule_word login_of_others;
    pickrule_word public_code;
    pickrule_change change;
} pickrule_vendor;

typedef struct pickrule_rung {
    uint64_t model;
    uint32_t job;
    pickrule_work work;
    uint32_t rung;
    uint32_t vendor;
    uint32_t program;
    pickrule_word keeps;
} pickrule_rung;

typedef struct pickrule_rows {
    const pickrule_account *accounts;
    const pickrule_loan *loans;
    const pickrule_binding *bindings;
    const pickrule_vendor *vendors;
    const pickrule_rung *rungs;
    uint32_t account_count;
    uint32_t loan_count;
    uint32_t binding_count;
    uint32_t vendor_count;
    uint32_t rung_count;
} pickrule_rows;

typedef struct pickrule_question {
    uint64_t person;
    uint64_t goal;
    uint32_t job;
    pickrule_work work;
    uint32_t rung;
    pickrule_code code;
    uint32_t logins;
    bool own_work;
} pickrule_question;

typedef enum {
    PICKRULE_NO_REASON = 0,
    PICKRULE_TOOK_BOUND,
    PICKRULE_TOOK_OLDEST,
    PICKRULE_TOOK_NEIGHBOUR,
    PICKRULE_WAITS,
    PICKRULE_NOTHING_FITS,
    PICKRULE_NO_RUNG,
    PICKRULE_NOBODY_ASKS,
    PICKRULE_NO_ACCOUNT,
    PICKRULE_BOUND_GONE,
    PICKRULE_NOT_YOURS,
    PICKRULE_NOT_FOR_OWN_WORK,
    PICKRULE_LOAN_OVER,
    PICKRULE_LOAN_OTHER_GOAL,
    PICKRULE_LOGIN_KIND,
    PICKRULE_LOGIN_OF_OTHERS,
    PICKRULE_PROGRAM_OF_OTHERS,
    PICKRULE_PUBLIC_CODE,
    PICKRULE_PRIVATE_CODE,
    PICKRULE_STOPPED,
    PICKRULE_LIMITED,
    PICKRULE_TOO_FAST,
    PICKRULE_NO_ROOM,
    PICKRULE_NOT_MEASURED
} pickrule_reason;

typedef struct pickrule_refusal {
    uint64_t account;
    uint32_t rung_row;
    pickrule_reason reason;
} pickrule_refusal;

typedef struct pickrule_answer {
    pickrule_refusal refused[PICKRULE_REFUSED_MOST];
    uint64_t account;
    uint64_t model;
    int64_t again_us;
    uint32_t program;
    uint32_t rung_row;
    uint32_t refused_count;
    uint32_t refused_more;
    pickrule_reason reason;
    bool again_known;
} pickrule_answer;

typedef enum {
    PICKRULE_PROPOSES_NOTHING = 0,
    PICKRULE_PROPOSES_MOST_ROOM,
    PICKRULE_PROPOSES_NEVER
} pickrule_proposes;

typedef struct pickrule_proposal {
    uint64_t account;
    pickrule_proposes reason;
} pickrule_proposal;

void pickrule_choose(const pickrule_rows *rows, const pickrule_question *question, int64_t now_us, pickrule_answer *answer);
__attribute__((warn_unused_result)) pickrule_proposal pickrule_propose(const pickrule_rows *rows, uint64_t person, uint32_t vendor);

#endif

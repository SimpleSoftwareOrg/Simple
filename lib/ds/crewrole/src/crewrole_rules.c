#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/crewrole/crewrole.h"

enum { FAULTS_ON_A_RUNG = 2, FAULTS_OF_PLAIN_WORK = 3 };

static bool can_be_plain(crewrole_job job) {
    return job == CREWROLE_CODER || job == CREWROLE_CLERK;
}

crewrole_work crewrole_class(crewrole_job job, crewrole_risk risk) {
    if (job == CREWROLE_CLERK) return CREWROLE_PLAIN;
    return job == CREWROLE_CODER && risk == CREWROLE_RISK_USUAL ? CREWROLE_PLAIN : CREWROLE_HARD;
}

crewrole_start crewrole_rung(crewrole_job job, crewrole_work work, uint32_t faults) {
    bool plain = work == CREWROLE_PLAIN && can_be_plain(job);
    uint32_t most = plain ? FAULTS_OF_PLAIN_WORK : FAULTS_ON_A_RUNG;
    if (crewrole_at(job) == NULL || faults >= most) return CREWROLE_ASK_PERSON;
    return plain && faults < FAULTS_ON_A_RUNG ? CREWROLE_RUNG_FIRST : CREWROLE_RUNG_SECOND;
}

bool crewrole_may_read(const crewrole_run *reader, const crewrole_run *author) {
    bool known = reader->number != 0 && reader->session != 0 && author->number != 0 && author->session != 0;
    return known && reader->number != author->number && reader->session != author->session;
}

#ifndef LIB_EDGE_DOORADD_SRC_DOORADD_INTERNAL_H
#define LIB_EDGE_DOORADD_SRC_DOORADD_INTERNAL_H

#include "lib/edge/dooradd/dooradd.h"
#include "lib/mod/members/catalog/members_rules.h"

enum { DOORADD_USED_ACT = 1, DOORADD_USED_INVITE = 2 };

typedef struct dooradd_job {
    const dooradd_setup *setup;
    const doortalk_request *request;
    dooradd_memory *memory;
    const people_person *member;
    const people_invite *invite;
    const acts_open *act;
    doortalk_open row;
    uint32_t key;
    uint8_t version;
    uint8_t key_version;
} dooradd_job;

bool dooradd_job_open(dooradd_job *job);
void dooradd_job_close(dooradd_job *job);

core_str_t dooradd_str(const dooradd_text *text);
bool dooradd_kept(dooradd_text *text, core_str_t from, size_t most);
bool dooradd_opened(const dooradd_job *job, const personseal_label *label, core_str_t sealed, dooradd_text *text);
bool dooradd_sealed(const dooradd_job *job, personseal_label *label, core_str_t text, dooradd_text *sealed);

bool dooradd_address_whole(core_str_t address);
bool dooradd_marked(dooradd_job *job, core_str_t address);
people_address dooradd_mark(const dooradd_job *job);
const people_person *dooradd_person_marked(const dooradd_job *job);
people_lists dooradd_lists(const dooradd_setup *setup);
bool dooradd_owner_can_sign_in(const dooradd_setup *setup);
uint32_t dooradd_next(uint32_t last, uint32_t given);
bool dooradd_used(const dooradd_given *given, uint8_t sort, uint64_t number);
void dooradd_use(dooradd_job *job, uint8_t sort, uint64_t number);

uint16_t dooradd_code_good(dooradd_job *job, core_str_t address, core_str_t signs);
bool dooradd_code_still(dooradd_job *job);
void dooradd_code_end(dooradd_memory *memory);

const people_invite *dooradd_invite_with(const dooradd_job *job, const uint8_t digest[PEOPLE_DIGEST_BYTES]);
const people_invite *dooradd_invite_still(const dooradd_job *job, uint32_t invite);
bool dooradd_invite_opened(const dooradd_job *job);
void dooradd_answer_link(dooradd_job *job);

core_str_t dooradd_name_shown(const dooradd_parts *parts);
void dooradd_ask(dooradd_job *job, core_str_t name);
void dooradd_second(dooradd_job *job, const doortalk_field *act);
const acts_open *dooradd_second_still(dooradd_job *job, uint64_t number);

uint16_t dooradd_may_come(const dooradd_job *job);
bool dooradd_events_ready(dooradd_job *job);
void dooradd_events_write(dooradd_job *job);

#endif

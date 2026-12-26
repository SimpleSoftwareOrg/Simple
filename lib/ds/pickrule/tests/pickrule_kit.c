#include "lib/ds/pickrule/tests/pickrule_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"

static pickrule_account account_of(uint64_t number, uint64_t owner, uint32_t vendor) {
    return (pickrule_account){
        .number = number,
        .owner = owner,
        .vendor = vendor,
        .login = PICKRULE_LOGIN_PLAN,
        .pace = PICKRULE_PACE_NOW,
        .of_factory_owner = true,
    };
}

static pickrule_vendor vendor_of(uint32_t number, uint32_t program) {
    return (pickrule_vendor){
        .number = number,
        .own_program = program,
        .login_of_others = PICKRULE_YES,
        .public_code = PICKRULE_YES,
        .change = PICKRULE_CHANGE_BY_PERSON,
    };
}

static pickrule_rung rung_of(uint32_t vendor, uint32_t program, uint64_t model) {
    return (pickrule_rung){
        .model = model,
        .job = KIT_JOB,
        .work = PICKRULE_HARD,
        .rung = KIT_RUNG,
        .vendor = vendor,
        .program = program,
        .keeps = PICKRULE_NO,
    };
}

static void fill_rows(pickrule_kit *kit) {
    kit->rows = (pickrule_rows){
        .accounts = kit->accounts,
        .loans = kit->loans,
        .bindings = kit->bindings,
        .vendors = kit->vendors,
        .rungs = kit->rungs,
        .account_count = KIT_ACCOUNTS,
        .vendor_count = 2,
        .rung_count = 2,
    };
}

void pickrule_kit_fill(pickrule_kit *kit) {
    fill_rows(kit);
    kit->accounts[KIT_AT_NEWER] = account_of(KIT_ANA_NEWER, KIT_ANA, KIT_NORTH);
    kit->accounts[KIT_AT_BEN] = account_of(KIT_BEN_NORTH, KIT_BEN, KIT_NORTH);
    kit->accounts[KIT_AT_OLDEST] = account_of(KIT_ANA_OLDEST, KIT_ANA, KIT_NORTH);
    kit->accounts[KIT_AT_SOUTH] = account_of(KIT_ANA_SOUTH, KIT_ANA, KIT_SOUTH);
    kit->vendors[0] = vendor_of(KIT_NORTH, KIT_NORTH_PROGRAM);
    kit->vendors[1] = vendor_of(KIT_SOUTH, KIT_SOUTH_PROGRAM);
    kit->rungs[0] = rung_of(KIT_NORTH, KIT_NORTH_PROGRAM, KIT_NORTH_MODEL);
    kit->rungs[1] = rung_of(KIT_SOUTH, KIT_SOUTH_PROGRAM, KIT_SOUTH_MODEL);
    kit->question = (pickrule_question){
        .person = KIT_ANA,
        .goal = KIT_GOAL,
        .job = KIT_JOB,
        .work = PICKRULE_HARD,
        .rung = KIT_RUNG,
        .code = PICKRULE_CODE_PUBLIC,
        .logins = PICKRULE_LOGIN_PLAN | PICKRULE_LOGIN_KEY,
    };
}

void pickrule_kit_choose(pickrule_kit *kit) {
    pickrule_choose(&kit->rows, &kit->question, KIT_NOW_US, &kit->answer);
}

void pickrule_kit_lend(pickrule_kit *kit, uint64_t person, uint64_t goal, int64_t until_us) {
    kit->loans[kit->rows.loan_count] = (pickrule_loan){KIT_BEN_NORTH, person, goal, until_us};
    kit->rows.loan_count++;
}

void pickrule_kit_bind(pickrule_kit *kit, uint64_t goal, uint64_t account) {
    kit->bindings[kit->rows.binding_count] = (pickrule_binding){goal, account, KIT_NORTH};
    kit->rows.binding_count++;
}

void pickrule_kit_empty(pickrule_kit *kit, pickrule_kit_place place, int64_t minutes) {
    kit->accounts[place].pace = PICKRULE_PACE_NO_ROOM;
    kit->accounts[place].reset_us = KIT_NOW_US + minutes * KIT_MINUTE_US;
    kit->accounts[place].reset_known = true;
}

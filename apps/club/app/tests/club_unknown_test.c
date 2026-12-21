#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_files.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"

enum { ANSWER_BYTES = 1024, SERIES_ROW = 2, SUMS_MAX = 256, AT_ONCE_MS = 1000 };

static char answer[ANSWER_BYTES];
static uint64_t sums_before[SUMS_MAX];
static uint64_t sums_after[SUMS_MAX];
static const char *sum_names[SUMS_MAX];
static uint32_t posting_audits_before;
static uint32_t desk_audits_before;
static uint32_t chan_audits_before;

static endpoints_tool *tools_now(uint16_t *count) {
    uint32_t bytes = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_FRONT, "endpoints.table", &bytes);
    endpoints_state *table = (endpoints_state *)(uintptr_t)state;
    if (table == NULL || bytes != sizeof *table) return NULL;
    *count = table->menu.tool_count;
    return table->menu.tools;
}

static bool same_place(call_address left, call_address right) {
    return left.system == right.system && left.slot == right.slot;
}

static uint16_t known_by(const endpoints_tool *tools, uint16_t count, call_address address) {
    uint16_t known = 0;
    for (uint16_t slot = 0; slot < count; slot++) {
        if (same_place(tools[slot].address, address)) known++;
    }
    return known;
}

static bool first_of_its_place(const endpoints_tool *tools, uint16_t slot) {
    return known_by(tools, slot, tools[slot].address) == 0u;
}

static bool ask(void) {
    uint32_t client = 0;
    core_str_t sent = {0};
    club_sim_host.client_count = 0;
    client = club_sim_tool("calendar", "\"action\":\"series\"");
    if (client == 0u || hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return false;
    if (hostsim_settle_calm(&club_sim_host) != HOSTSIM_RUNNING) return false;
    sent = hostsim_answer_of(&club_sim_host, client);
    if (sent.len == 0u || sent.len >= ANSWER_BYTES) return false;
    memcpy(answer, sent.ptr, sent.len);
    answer[sent.len] = 0;
    return true;
}

static endpoints_tool *calendar_list(endpoints_tool *tools, uint16_t count) {
    for (uint16_t slot = 0; slot < count; slot++) {
        if (tools[slot].address.system == CLUB_VENUE + 1u && tools[slot].address.slot == 1u && tools[slot].row == SERIES_ROW) return &tools[slot];
    }
    return NULL;
}

static bool refused_at_once(endpoints_tool *lent, call_address address, uint16_t number) {
    endpoints_tool kept = *lent;
    uint64_t asked = hostsim_now(&club_sim_host);
    uint64_t waited = 0;
    bool answered = false;
    lent->address = address;
    lent->row = number;
    answered = ask();
    *lent = kept;
    waited = hostsim_now(&club_sim_host) - asked;
    if (answered && waited < AT_ONCE_MS && strstr(answer, "\"isError\":true") != NULL) return true;
    (void)fprintf(stderr, "system %u table %u tool %u, %u ms: %s\n", (unsigned)address.system, (unsigned)address.slot, (unsigned)number,
                  (unsigned)waited, answered ? answer : "no answer");
    return false;
}

static uint64_t mixed(uint64_t sum, const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) sum = (sum ^ bytes[index]) * 1099511628211u;
    return sum;
}

static uint64_t posting_access_sum(const unsigned char *bytes, uint32_t count) {
    static posting_ask_access copy;
    if (count != sizeof copy) return 0;
    memcpy(&copy, bytes, sizeof copy);
    memset(copy.audits, 0, sizeof copy.audits);
    copy.audit_head = 0;
    copy.audit_count = 0;
    copy.audit_total = 0;
    return mixed(14695981039346656037u, (const unsigned char *)&copy, sizeof copy);
}

static uint64_t desk_ask_non_audit_sum(const unsigned char *bytes, uint32_t count) {
    static desk_ask_state copy;
    if (count != sizeof copy) return 0;
    memcpy(&copy, bytes, sizeof copy);
    memset(copy.audits, 0, sizeof copy.audits);
    copy.audit_head = 0;
    copy.audit_count = 0;
    copy.audit_total = 0;
    return mixed(14695981039346656037u, (const unsigned char *)&copy, sizeof copy);
}

static uint64_t club_unknown_chan_owners_sum(const unsigned char *bytes, uint32_t count) {
    static chan_setup_state copy;
    if (count != sizeof copy) return 0;
    memcpy(&copy, bytes, sizeof copy);
    memset(copy.audits, 0, sizeof copy.audits);
    copy.audit_head = 0;
    copy.audit_count = 0;
    copy.audit_total = 0;
    return mixed(14695981039346656037u, (const unsigned char *)&copy, sizeof copy);
}

static uint64_t module_sum(uint16_t system, const ev_module *module) {
    uint64_t sum = 14695981039346656037u;
    for (uint16_t index = 0; index < module->selector_count; index++) {
        uint32_t bytes = 0;
        const char *name = module->selectors[index].name;
        const unsigned char *state = hostsim_state(&club_sim_host, system, name, &bytes);
        if (state == NULL) continue;
        if (strcmp(name, "mail.inbox_audit") == 0 || strcmp(name, "sources.setup_audit") == 0) continue;
        if (strcmp(name, "editorial.posting_access") == 0) sum = posting_access_sum(state, bytes);
        else if (strcmp(name, "assist.desk_ask") == 0) sum = desk_ask_non_audit_sum(state, bytes);
        else if (strcmp(name, "channels.setup_owners") == 0) sum = club_unknown_chan_owners_sum(state, bytes);
        else sum = mixed(sum, state, bytes);
    }
    return sum;
}

static uint32_t sums_of(uint64_t sums[SUMS_MAX], const char *names[SUMS_MAX]) {
    uint32_t count = 0;
    for (uint16_t number = 0; number < club_application.system_count; number++) {
        const ev_system *system = club_application.systems[number];
        for (uint16_t part = 0; number != CLUB_FRONT && part < system->subsystem_count; part++) {
            for (uint16_t slot = 0; slot < system->subsystems[part].instance_count && count < SUMS_MAX; slot++) {
                names[count] = system->subsystems[part].instances[slot].module->name;
                sums[count++] = module_sum(number, system->subsystems[part].instances[slot].module);
            }
        }
    }
    return count;
}

static uint32_t places_asked(ctest_t *test, endpoints_tool *tools, uint16_t count, endpoints_tool *lent) {
    uint32_t places = 0;
    for (uint16_t slot = 0; slot < count; slot++) {
        call_address address = tools[slot].address;
        if (!first_of_its_place(tools, slot)) continue;
        CHECK(test, refused_at_once(lent, address, known_by(tools, count, address)));
        CHECK(test, refused_at_once(lent, address, CALL_TOOL_MAX));
        places++;
    }
    return places;
}

static void check_same_sums(ctest_t *test, uint32_t sums) {
    CHECK(test, sums > 0u && sums < SUMS_MAX);
    CHECK_EQ_U64(test, sums_of(sums_after, sum_names), sums);
    for (uint32_t index = 0; index < sums; index++) {
        CHECK(test, sums_before[index] == sums_after[index]);
        if (sums_before[index] != sums_after[index]) (void)fprintf(stderr, "changed: %s\n", sum_names[index]);
    }
}

static void check_audit_bumps(ctest_t *test) {
    uint32_t bytes = 0;
    const posting_ask_access *access = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posting_access", &bytes);
    const desk_ask_state *desk = hostsim_state(&club_sim_host, CLUB_POSTING, "assist.desk_ask", &bytes);
    const chan_setup_state *chan = hostsim_state(&club_sim_host, CLUB_POSTING, "channels.setup_owners", &bytes);
    CHECK(test, access != NULL && desk != NULL && chan != NULL);
    if (access != NULL) CHECK_EQ_U64(test, access->audit_total, posting_audits_before + 2u);
    if (desk != NULL) CHECK_EQ_U64(test, desk->audit_total, desk_audits_before + 2u);
    if (chan != NULL) CHECK_EQ_U64(test, chan->audit_total, chan_audits_before + 2u);
}

static void record_audits(void) {
    uint32_t bytes = 0;
    const posting_ask_access *access = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posting_access", &bytes);
    const desk_ask_state *desk = hostsim_state(&club_sim_host, CLUB_POSTING, "assist.desk_ask", &bytes);
    const chan_setup_state *chan = hostsim_state(&club_sim_host, CLUB_POSTING, "channels.setup_owners", &bytes);
    posting_audits_before = access != NULL ? access->audit_total : 0u;
    desk_audits_before = desk != NULL ? desk->audit_total : 0u;
    chan_audits_before = chan != NULL ? chan->audit_total : 0u;
}

static void t_every_system_refuses_a_tool_it_does_not_know(ctest_t *test) {
    uint16_t count = 0;
    uint32_t sums = 0;
    endpoints_tool *tools = NULL;
    endpoints_tool *lent = NULL;
    CHECK(test, club_files_ready());
    tools = tools_now(&count);
    lent = tools == NULL ? NULL : calendar_list(tools, count);
    CHECK(test, lent != NULL && ask() && strstr(answer, "\"isError\":false") != NULL);
    if (lent == NULL) return;
    record_audits();
    sums = sums_of(sums_before, sum_names);
    CHECK_EQ_U64(test, places_asked(test, tools, count, lent), CLUB_TABLES);
    check_same_sums(test, sums);
    check_audit_bumps(test);
}

CTEST_SUITE("club_unknown", {"every_system_refuses_a_tool_it_does_not_know", t_every_system_refuses_a_tool_it_does_not_know})

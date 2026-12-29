#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_inbox_support.h"
#include "ctest/ctest.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/system/posting_system.h"

enum { CLUB_INBOX_TEST_POSTING = 6, CLUB_INBOX_TEST_ASK_AT_MS = 60000 };

static const ev_subsystem club_inbox_test_stub_parts[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = NULL, .instance_count = 0}};

static const ev_system club_inbox_test_stub_system = {
    .name = "inbox_stub", .subsystems = club_inbox_test_stub_parts, .subsystem_count = 1,
    .step_bytes = 65536, .inbox_bytes = 0, .inbox_inputs = 0};

static const uint16_t club_inbox_test_front_controls[] = {
    MCP_CLOCK_TICK, MCP_CLOCK_WAKE, MCP_DECLARE_ROW, MCP_ENDPOINTS_VERDICT, MCP_OUTCALL_WANT, MCP_OUTCALL_GO,
    MCP_OUTCALL_RESULT, MCP_OUTCALL_DONE, MCP_OUTCALL_REQUEST, MCP_OUTCALL_ANSWERED, NOTIFY_OPENED,
};

static const uint16_t club_inbox_test_outside_controls[] = {
    ICASH_OUTCALL_RESULT, ICASH_OUTCALL_DONE, ICASH_OUTCALL_REQUEST, ICASH_OUTCALL_ANSWERED,
    D1_ENDED, D1_OUTCALL_RESULT, D1_OUTCALL_DONE, D1_OUTCALL_REQUEST, D1_OUTCALL_ANSWERED,
    VIVA_OUTCALL_RESULT, VIVA_OUTCALL_DONE, VIVA_OUTCALL_REQUEST, VIVA_OUTCALL_ANSWERED,
};

static bool club_inbox_test_kind_in(const uint16_t *kinds, uint32_t count, uint16_t kind) {
    for (uint32_t index = 0; index < count; index++) {
        if (kinds[index] == kind) return true;
    }
    return false;
}

static bool club_inbox_test_control_kind(uint16_t system, uint16_t kind) {
    if (system == CLUB_FRONT + 1u) {
        uint32_t count = sizeof club_inbox_test_front_controls / sizeof club_inbox_test_front_controls[0];
        return club_inbox_test_kind_in(club_inbox_test_front_controls, count, kind);
    }
    if (system == CLUB_OUTSIDE + 1u) {
        uint32_t count = sizeof club_inbox_test_outside_controls / sizeof club_inbox_test_outside_controls[0];
        return club_inbox_test_kind_in(club_inbox_test_outside_controls, count, kind);
    }
    return false;
}

static bool club_inbox_test_keep_rec(void *context, const rawfile_record *rec) {
    club_inbox_test_snap *snap = context;
    if (rec->system < 1u || rec->system > 7u) return true;
    if (rec->type == RAWFILE_RECEIVED || club_inbox_test_control_kind(rec->system, rec->head.kind)) return true;
    if (rec->system == CLUB_INBOX_TEST_POSTING + 1u && rec->head.kind == POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING) return true;
    if (snap->count >= CLUB_INBOX_TEST_RECS || rec->head.len > CLUB_INBOX_TEST_KEEP_BYTES - snap->used) return false;
    snap->recs[snap->count] = (club_inbox_test_rec){.system = rec->system, .kind = rec->head.kind,
                                                     .type = rec->type, .offset = snap->used, .len = rec->head.len};
    if (rec->head.len > 0u) memcpy(snap->bytes + snap->used, rec->payload, rec->head.len);
    snap->used += rec->head.len;
    snap->count += 1u;
    return true;
}

static uint16_t club_inbox_test_seven_actions(declare_action *kept) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < FRONT_ACTIONS; index++) {
        if (strcmp(front_actions[index].family, "inbox") != 0) kept[count++] = front_actions[index];
    }
    return count;
}

static uint16_t club_inbox_test_seven_families(declare_family *kept) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < FRONT_FAMILIES; index++) {
        if (strcmp(front_table.families[index].name, "inbox") != 0) kept[count++] = front_table.families[index];
    }
    return count;
}

static uint16_t club_inbox_test_seven_routes(ev_route *kept) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from != CLUB_INBOX && route->into != CLUB_INBOX) kept[count++] = *route;
    }
    return count;
}

static uint16_t club_inbox_test_seven_bindings(root_binding *kept) {
    const root_config *full = club_sim_root(0);
    uint16_t count = 0;
    for (uint16_t index = 0; index < full->binding_count; index++) {
        if (full->bindings[index].system != CLUB_INBOX) kept[count++] = full->bindings[index];
    }
    return count;
}

static void club_inbox_test_build_seven_front(club_inbox_test_seven *seven) {
    seven->front = front_system;
    memcpy(seven->parts, front_system.subsystems, sizeof seven->parts);
    memcpy(seven->instances, seven->parts[0].instances, sizeof seven->instances);
    memcpy(seven->binds, seven->instances[1].binds, 7u * sizeof seven->binds[0]);
    memcpy(&seven->binds[7], &seven->instances[1].binds[8], 4u * sizeof seven->binds[0]);
    seven->instances[1].binds = seven->binds;
    seven->instances[1].bind_count = 11u;
    memcpy(&seven->declared, seven->instances[5].initial, sizeof seven->declared);
    seven->declared.table.families = seven->families;
    seven->declared.table.family_count = club_inbox_test_seven_families(seven->families);
    seven->declared.table.actions = seven->actions;
    seven->declared.table.action_count = club_inbox_test_seven_actions(seven->actions);
    seven->instances[5].initial = &seven->declared;
    seven->parts[0].instances = seven->instances;
    seven->front.subsystems = seven->parts;
    seven->systems[CLUB_FRONT] = &seven->front;
}

static bool club_inbox_test_build_seven_posting(club_inbox_test_seven *seven) {
    uint32_t view_index = 0u;
    bool view_found = false;
    seven->posting = posting_system;
    memcpy(seven->posting_parts, posting_system.subsystems, sizeof seven->posting_parts);
    memcpy(seven->posting_instances, posting_system.subsystems[0].instances,
           POSTING_EDITORIAL_INSTANCES * sizeof seven->posting_instances[0]);
    seven->nofold_selector = (ev_selector){.name = "editorial.posting_view_messages", .offset = 0,
                                           .bytes = sizeof(posting_facts_state)};
    seven->nofold_view = posting_facts_module;
    seven->nofold_view.selectors = &seven->nofold_selector;
    seven->nofold_view.selector_count = 1;
    for (view_index = 0u; view_index < POSTING_EDITORIAL_INSTANCES; view_index++) {
        if (seven->posting_instances[view_index].module != &posting_facts_module) continue;
        seven->posting_instances[view_index].module = &seven->nofold_view;
        view_found = true;
    }
    if (!view_found) return false;
    seven->posting_parts[0].instances = seven->posting_instances;
    seven->posting.subsystems = seven->posting_parts;
    seven->systems[CLUB_INBOX_TEST_POSTING] = &seven->posting;
    return true;
}

static void club_inbox_test_build_seven(void) {
    club_inbox_test_seven *seven = &club_inbox_test_seven_env;
    seven->host = club_host;
    seven->application = club_application;
    seven->application.routes = seven->routes;
    seven->application.route_count = club_inbox_test_seven_routes(seven->routes);
    for (uint16_t index = 0; index < CLUB_SYSTEMS; index++) seven->systems[index] = club_application.systems[index];
    seven->systems[CLUB_INBOX] = &club_inbox_test_stub_system;
    club_inbox_test_build_seven_front(seven);
    if (!club_inbox_test_build_seven_posting(seven)) return;
    seven->application.systems = seven->systems;
    seven->host.application = &seven->application;
    seven->root = *club_sim_root(0);
    seven->root.host = &seven->host;
    seven->root.bindings = seven->bindings;
    seven->root.binding_count = club_inbox_test_seven_bindings(seven->bindings);
    seven->root.check = NULL;
}

static bool club_inbox_test_scan_rec(void *context, const rawfile_record *rec) {
    club_inbox_test_scan *scan = context;
    if (scan->len == 0u || scan->len > rec->head.len) return true;
    for (uint32_t pos = 0; pos + scan->len <= rec->head.len; pos++) {
        if (memcmp(rec->payload + pos, scan->needle, scan->len) == 0) scan->found = true;
    }
    return true;
}

static bool club_inbox_test_log_lacks(const char *needle) {
    club_inbox_test_scan scan = {.needle = needle, .len = strlen(needle), .found = false};
    if (hostsim_records(&club_sim_host, club_inbox_test_scan_rec, &scan) != RAWFILE_OK) return false;
    return !scan.found;
}

static bool club_inbox_test_inbox_kind(uint16_t kind) {
    return kind == EV_KIND_STARTED || kind == MAIL_CLOCK_TICK || kind == MAIL_CLOCK_WAKE ||
           kind == MAIL_DECLARE_ROW || kind == SOURCES_CLOCK_TICK || kind == SOURCES_CLOCK_WAKE ||
           kind == SOURCES_DECLARE_ROW || kind == MAIL_WAITING_SUMMARY || kind == MAIL_WAITING_FOR_POSTING;
}

static bool club_inbox_test_inbox_rec(void *context, const rawfile_record *rec) {
    uint32_t *bad = context;
    if (rec->system != CLUB_INBOX + 1u || rec->type != RAWFILE_EVENT) return true;
    if (!club_inbox_test_inbox_kind(rec->head.kind)) *bad += 1u;
    return true;
}

static uint32_t club_inbox_test_next_of(const club_inbox_test_snap *snap, uint16_t system, uint32_t from) {
    while (from < snap->count && snap->recs[from].system != system) from++;
    return from;
}

static void club_inbox_test_rec_equal(ctest_t *test, const club_inbox_test_snap *left, const club_inbox_test_snap *right,
                                      const uint32_t *places) {
    const club_inbox_test_rec *first = &left->recs[places[0]];
    const club_inbox_test_rec *second = &right->recs[places[1]];
    CHECK_EQ_U64(test, first->kind, second->kind);
    CHECK_EQ_U64(test, first->type, second->type);
    CHECK_EQ_MEM(test, left->bytes + first->offset, first->len, right->bytes + second->offset, second->len);
}

static void club_inbox_test_snap_equal(ctest_t *test, const club_inbox_test_snap *left, const club_inbox_test_snap *right) {
    CHECK_EQ_U64(test, left->count, right->count);
    CHECK_EQ_U64(test, left->used, right->used);
    for (uint16_t system = 1; system <= 7u; system++) {
        uint32_t places[2] = {club_inbox_test_next_of(left, system, 0), club_inbox_test_next_of(right, system, 0)};
        while (places[0] < left->count && places[1] < right->count) {
            club_inbox_test_rec_equal(test, left, right, places);
            places[0] = club_inbox_test_next_of(left, system, places[0] + 1);
            places[1] = club_inbox_test_next_of(right, system, places[1] + 1);
        }
        CHECK(test, places[0] == left->count && places[1] == right->count);
    }
}

static void club_inbox_test_every_tool_has_a_row(ctest_t *test) {
    uint32_t bytes = 0;
    const endpoints_state *table = hostsim_state(&club_sim_host, CLUB_FRONT, "endpoints.table", &bytes);
    CHECK(test, table != NULL && bytes == sizeof *table);
    if (table == NULL || bytes != sizeof *table) return;
    CHECK(test, table->menu.tool_count > 0u);
    CHECK_EQ_U64(test, table->menu.action_count, table->menu.tool_count);
}

static void club_inbox_test_served_day(ctest_t *test) {
    uint64_t now = hostsim_now(&club_sim_host);
    CHECK(test, now < CLUB_INBOX_TEST_ASK_AT_MS);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_INBOX_TEST_ASK_AT_MS - now), HOSTSIM_RUNNING);
    CHECK(test, club_inbox_test_ok("caller01", "people", "\"action\":\"list\""));
    CHECK(test, strncmp(club_inbox_test_reply, "HTTP/1.1 200 ", 13u) == 0);
    club_inbox_test_every_tool_has_a_row(test);
    CHECK(test, club_inbox_test_run_for(CLUB_INBOX_TEST_DAY_MS));
}

static void club_inbox_test_t_silent_day(ctest_t *test) {
    uint32_t bad = 0;
    memset(&club_inbox_test_snap_seven, 0, sizeof club_inbox_test_snap_seven);
    memset(&club_inbox_test_snap_full, 0, sizeof club_inbox_test_snap_full);
    club_inbox_test_build_seven();
    CHECK_EQ_U64(test, club_inbox_test_seven_env.application.route_count, CLUB_INBOX_TEST_SEVEN_ROUTES);
    CHECK_EQ_U64(test, club_inbox_test_seven_env.root.binding_count, CLUB_INBOX_TEST_SEVEN_BINDINGS);
    CHECK(test, club_inbox_test_start_with(&club_inbox_test_seven_env.root));
    club_inbox_test_served_day(test);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_test_keep_rec, &club_inbox_test_snap_seven), RAWFILE_OK);
    CHECK(test, club_inbox_test_start());
    club_inbox_test_served_day(test);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_test_keep_rec, &club_inbox_test_snap_full), RAWFILE_OK);
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_test_inbox_rec, &bad), RAWFILE_OK);
    CHECK_EQ_U64(test, bad, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.reviews_calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.other_calls, 0u);
    club_inbox_test_snap_equal(test, &club_inbox_test_snap_seven, &club_inbox_test_snap_full);
}

static void club_inbox_test_add_people(ctest_t *test) {
    CHECK(test, club_inbox_test_ok("caller01", "people",
        "\"action\":\"add\",\"name\":\"Guest Two\",\"email\":\"caller02@example.org\""));
    CHECK(test, club_inbox_test_ok("caller01", "people",
        "\"action\":\"add\",\"name\":\"Guest Three\",\"email\":\"caller03@example.org\""));
}

static void club_inbox_test_add_chat(ctest_t *test) {
    CHECK(test, club_inbox_test_hash_text(club_inbox_test_chat_preimage, club_inbox_test_chat_hash));
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"caller_add\",\"source\":\"telegram\",\"chat_hash\":\"%s\"", club_inbox_test_chat_hash);
    CHECK(test, club_inbox_test_ok("caller01", "inbox", club_inbox_test_args));
}

static void club_inbox_test_enable_telegram(ctest_t *test) {
    CHECK(test, club_inbox_test_ok("caller01", "inbox",
        "\"action\":\"source_set\",\"source\":\"telegram\",\"enabled\":true,\"period_s\":86400,\"timeout_s\":0,\"limit\":20"));
    CHECK(test, club_inbox_test_run_for(CLUB_INBOX_TEST_WAIT_MS));
}

static void club_inbox_test_check_source_request(ctest_t *test) {
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 1u);
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.reviews_calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.other_calls, 0u);
    CHECK_EQ_STR(test, club_inbox_test_net.poll.path, club_inbox_test_poll_path);
    CHECK_EQ_STR(test, club_inbox_test_net.poll.method, "POST");
    CHECK_EQ_STR(test, club_inbox_test_net.poll.type, "application/json");
    CHECK_EQ_STR(test, club_inbox_test_net.poll.body, club_inbox_test_poll_body);
    CHECK_EQ_U64(test, club_inbox_test_net.poll.body_len, strlen(club_inbox_test_poll_body));
}

static void club_inbox_test_owner_thread(ctest_t *test) {
    CHECK(test, club_inbox_test_ok("caller01", "inbox", "\"action\":\"waiting\""));
    CHECK(test, strstr(club_inbox_test_reply, "waiting=1") != NULL);
    CHECK(test, club_inbox_test_after_hex("waiting=1", club_inbox_test_thread, 32u));
}

static void club_inbox_test_zero_oracle(ctest_t *test) {
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"get\",\"thread_id\":\"%s\"", club_inbox_test_thread);
    CHECK(test, club_inbox_test_refused("caller02", "inbox", club_inbox_test_args));
    CHECK(test, strstr(club_inbox_test_reply, "Not found: no such thread.") != NULL);
    memcpy(club_inbox_test_first_reply, club_inbox_test_reply, sizeof club_inbox_test_first_reply);
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"get\",\"thread_id\":\"%s\"", club_inbox_test_missing_thread);
    CHECK(test, club_inbox_test_refused("caller02", "inbox", club_inbox_test_args));
    CHECK_EQ_STR(test, club_inbox_test_reply, club_inbox_test_first_reply);
}

static void club_inbox_test_grant_and_list(ctest_t *test) {
    CHECK(test, club_inbox_test_ok("caller01", "inbox", "\"action\":\"access_grant\",\"person\":2"));
    CHECK(test, club_inbox_test_ok("caller02", "inbox", "\"action\":\"waiting\""));
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_thread) != NULL);
    CHECK(test, strstr(club_inbox_test_reply, "waiting=1") != NULL);
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"get\",\"thread_id\":\"%s\"", club_inbox_test_thread);
    CHECK(test, club_inbox_test_ok("caller02", "inbox", club_inbox_test_args));
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_thread) != NULL);
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_inbound) == NULL);
}

static void club_inbox_test_grant_refusals(ctest_t *test) {
    CHECK(test, club_inbox_test_refused("caller02", "inbox", "\"action\":\"access_grant\",\"person\":3"));
    CHECK(test, strstr(club_inbox_test_reply, "Refused: owner access is required.") != NULL);
    CHECK(test, club_inbox_test_refused("caller02", "inbox", "\"action\":\"reply_approve\""));
    CHECK(test, strstr(club_inbox_test_reply, "only owners can approve a reply") != NULL);
    CHECK(test, club_inbox_test_refused("caller03", "inbox", "\"action\":\"waiting\""));
    CHECK(test, strstr(club_inbox_test_reply, "Not found: no such thread.") != NULL);
}

static void club_inbox_test_draft_only(ctest_t *test) {
    CHECK(test, club_inbox_test_hash_text(club_inbox_test_reply_text, club_inbox_test_reply_hash));
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"reply_draft\",\"thread_id\":\"%s\",\"nonce\":\"%s\","
                   "\"text_blob\":{\"hash\":\"%s\",\"bytes\":%u}",
                   club_inbox_test_thread, club_inbox_test_nonce, club_inbox_test_reply_hash,
                   (unsigned)strlen(club_inbox_test_reply_text));
    CHECK(test, club_inbox_test_ok("caller01", "inbox", club_inbox_test_args));
    CHECK(test, strstr(club_inbox_test_reply, "drafted=") != NULL);
    CHECK(test, club_inbox_test_after_hex("drafted=", club_inbox_test_reply_id, 32u));
    CHECK(test, club_inbox_test_run_for(CLUB_INBOX_TEST_SETTLE_MS));
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 1u);
}

static void club_inbox_test_approve_and_send(ctest_t *test) {
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"reply_approve\",\"reply_id\":\"%s\",\"expected_hash\":\"%s\",\"revision\":1",
                   club_inbox_test_reply_id, club_inbox_test_reply_hash);
    CHECK(test, club_inbox_test_ok("caller01", "inbox", club_inbox_test_args));
    CHECK(test, strstr(club_inbox_test_reply, "approved=") != NULL);
    CHECK(test, club_inbox_test_run_for(CLUB_INBOX_TEST_WAIT_MS));
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 1u);
    CHECK_EQ_STR(test, club_inbox_test_net.send.path, club_inbox_test_send_path);
    CHECK_EQ_STR(test, club_inbox_test_net.send.method, "POST");
    CHECK_EQ_STR(test, club_inbox_test_net.send.type, "application/json");
    CHECK_EQ_STR(test, club_inbox_test_net.send.body, club_inbox_test_send_body);
    CHECK_EQ_U64(test, club_inbox_test_net.send.body_len, strlen(club_inbox_test_send_body));
    CHECK(test, strstr(club_inbox_test_net.send.body, "parse_mode") == NULL);
}

static void club_inbox_test_check_sent_state(ctest_t *test) {
    (void)snprintf(club_inbox_test_args, sizeof club_inbox_test_args,
                   "\"action\":\"get\",\"thread_id\":\"%s\"", club_inbox_test_thread);
    CHECK(test, club_inbox_test_ok("caller01", "inbox", club_inbox_test_args));
    CHECK(test, strstr(club_inbox_test_reply, "state=sent") != NULL);
    CHECK(test, strstr(club_inbox_test_reply, "state=answered") != NULL);
    CHECK(test, club_inbox_test_ok("caller01", "inbox", "\"action\":\"waiting\""));
    CHECK(test, strstr(club_inbox_test_reply, "waiting=0") != NULL);
    CHECK(test, club_inbox_test_run_for(CLUB_INBOX_TEST_SETTLE_MS));
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 1u);
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 1u);
}

static void club_inbox_test_audit(ctest_t *test) {
    CHECK(test, club_inbox_test_ok("caller01", "inbox", "\"action\":\"audit\",\"show\":\"allowed\""));
    CHECK(test, strstr(club_inbox_test_reply, "audit=allowed") != NULL);
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_inbound) == NULL);
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_chat_digits) == NULL);
    CHECK(test, strstr(club_inbox_test_reply, club_inbox_test_reply_text) == NULL);
}

static void club_inbox_test_check_routes(ctest_t *test) {
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from == CLUB_INBOX) CHECK(test, route->from_kind != SOURCES_HOOKS_RECEIVED);
        if (route->into == CLUB_INBOX) CHECK(test, route->into_kind != SOURCES_HOOKS_RECEIVED);
    }
}

static void club_inbox_test_check_bindings(ctest_t *test) {
    uint16_t hooks = 0;
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].system != CLUB_INBOX || club_bindings[index].kind != SOURCES_HOOKS_RECEIVED) continue;
        CHECK_EQ_U64(test, club_bindings[index].driver, ROOT_DRIVER_HOOKS);
        hooks++;
    }
    CHECK_EQ_U64(test, hooks, 1u);
}

static void club_inbox_test_check_outlets(ctest_t *test) {
    for (uint16_t index = 0; index < club_application.systems[CLUB_INBOX]->outlet_count; index++) {
        CHECK(test, club_application.systems[CLUB_INBOX]->outlets[index].kind != SOURCES_HOOKS_RECEIVED);
    }
}

static void club_inbox_test_hooks_bound(ctest_t *test) {
    club_inbox_test_check_routes(test);
    club_inbox_test_check_bindings(test);
    club_inbox_test_check_outlets(test);
    CHECK_EQ_U64(test, front_table.endpoint_count, 1u);
    CHECK_EQ_STR(test, front_table.endpoints[0].path, "/mcp");
}

static void club_inbox_test_t_flow(ctest_t *test) {
    CHECK(test, club_inbox_test_start());
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 0u);
    CHECK_EQ_U64(test, club_inbox_test_net.send.calls, 0u);
    club_inbox_test_add_people(test);
    club_inbox_test_add_chat(test);
    CHECK_EQ_U64(test, club_inbox_test_net.poll.calls, 0u);
    club_inbox_test_enable_telegram(test);
    club_inbox_test_check_source_request(test);
    club_inbox_test_owner_thread(test);
    club_inbox_test_zero_oracle(test);
    club_inbox_test_grant_and_list(test);
    club_inbox_test_grant_refusals(test);
    club_inbox_test_draft_only(test);
    club_inbox_test_approve_and_send(test);
    club_inbox_test_check_sent_state(test);
    club_inbox_test_audit(test);
    club_inbox_test_hooks_bound(test);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_inbox_test_log_lacks(club_inbox_test_inbound));
    CHECK(test, club_inbox_test_log_lacks(club_inbox_test_chat_digits));
    CHECK(test, club_inbox_test_log_lacks(club_inbox_test_reply_text));
    CHECK(test, club_inbox_test_log_lacks("fake-inbox-token-001"));
}

typedef struct club_inbox_test_posting_pair {
    bool has_source;
    bool has_target;
    unsigned char source[MAIL_WAITING_FOR_POSTING_BYTES];
    unsigned char target[MAIL_WAITING_FOR_POSTING_BYTES];
} club_inbox_test_posting_pair;

static bool club_inbox_test_posting_rec(void *context, const rawfile_record *rec) {
    club_inbox_test_posting_pair *pair = context;
    if ((rec->type != RAWFILE_EVENT && rec->type != RAWFILE_RECEIVED) ||
        rec->head.len != MAIL_WAITING_FOR_POSTING_BYTES) return true;
    if (rec->system == CLUB_INBOX + 1u && rec->head.kind == MAIL_WAITING_FOR_POSTING) {
        memcpy(pair->source, rec->payload, MAIL_WAITING_FOR_POSTING_BYTES);
        pair->has_source = true;
    }
    if (rec->system == CLUB_INBOX_TEST_POSTING + 1u && rec->head.kind == POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING) {
        memcpy(pair->target, rec->payload, MAIL_WAITING_FOR_POSTING_BYTES);
        pair->has_target = true;
    }
    return true;
}

static void club_inbox_test_t_route_carries_waiting_for_posting_bytes(ctest_t *test) {
    club_inbox_test_posting_pair pair;
    memset(&pair, 0, sizeof pair);
    CHECK(test, club_inbox_test_start());
    club_inbox_test_add_people(test);
    club_inbox_test_add_chat(test);
    club_inbox_test_enable_telegram(test);
    club_inbox_test_owner_thread(test);
    {
        uint32_t at_s = (uint32_t)(hostsim_wall_ms(&club_sim_host) / 1000u);
        clock_tick tick = {.at_s = at_s, .asked_s = at_s};
        evhost_input input = {.system = CLUB_INBOX, .kind = MAIL_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
        CHECK_EQ_I64(test, evhost_push(&club_sim_host.memory.host, &input), EVHOST_OK);
        CHECK_EQ_I64(test, hostsim_turn(&club_sim_host), HOSTSIM_RUNNING);
        CHECK_EQ_I64(test, hostsim_settle(&club_sim_host), HOSTSIM_RUNNING);
    }
    CHECK(test, club_inbox_test_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"));

    CHECK(test, club_inbox_test_ok("caller01", "posting", "\"action\":\"waiting_all\""));

    CHECK(test, strstr(club_inbox_test_reply, "messages count=1 oldest_age_s=") != NULL);
    CHECK(test, strstr(club_inbox_test_reply, "action=inbox_waiting") != NULL);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_test_posting_rec, &pair), RAWFILE_OK);
    CHECK(test, pair.has_source);
    CHECK(test, pair.has_target);
    CHECK_EQ_MEM(test, pair.source, MAIL_WAITING_FOR_POSTING_BYTES, pair.target, MAIL_WAITING_FOR_POSTING_BYTES);
}

CTEST_SUITE("club_inbox",
            {"silent_day_matches_seven_systems", club_inbox_test_t_silent_day},
            {"inbox_flow_through_endpoint", club_inbox_test_t_flow},
            {"route_carries_waiting_for_posting_bytes", club_inbox_test_t_route_carries_waiting_for_posting_bytes})

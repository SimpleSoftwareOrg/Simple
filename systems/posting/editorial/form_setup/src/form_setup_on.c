#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"

typedef struct form_setup_kind {
    const char *name;
    void (*apply)(form_setup_run *run);
} form_setup_kind;

static const form_setup_kind FORM_SETUP_KINDS[] = {
    {"week_batch_add", form_setup_apply_week_add},
    {"week_batch_remove", form_setup_apply_week_remove},
    {"route_story", form_setup_apply_story},
    {"route_form", form_setup_apply_route},
    {"image_form", form_setup_apply_image},
    {"test_account", form_setup_apply_account},
};

static void form_setup_fill_reply(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, *text);
}

static void form_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    rows_reply reply = {.fill = form_setup_fill_reply, .subject = &text, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail;
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = form_setup_emit_reply(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

static void form_setup_audit(const form_setup_run *run, const form_setup_spec *spec) {
    editorial_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->call->ticket.tool;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = FORM_SETUP_SETTING_KIND;
    audit.outcome = spec->outcome;
    audit.reason = spec->reason;
    (void)form_setup_emit_audited(run->out, &audit);
}

static void form_setup_finish(const form_setup_run *run, const form_setup_spec *spec) {
    form_setup_audit(run, spec);
    form_setup_send_reply(run->out, run->call->ticket.conn, spec->text, spec->is_error);
}

void form_setup_accept(const form_setup_run *run) {
    form_setup_spec spec = {.text = core_buf_str(&run->sentence), .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED};
    form_setup_finish(run, &spec);
}

void form_setup_accept_text(const form_setup_run *run, const char *text) {
    form_setup_spec spec = {.text = core_str_from_cstr(text), .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED};
    form_setup_finish(run, &spec);
}

void form_setup_refuse(const form_setup_run *run, uint8_t reason, const char *text) {
    bool is_kept = reason == FORM_SETUP_REASON_NOT_OWNER || reason == FORM_SETUP_REASON_BUSY ||
                   reason == FORM_SETUP_REASON_DUPLICATE || reason == FORM_SETUP_REASON_NO_ZONE;
    uint8_t outcome = is_kept ? EDITORIAL_SETUP_OUTCOME_REFUSED : EDITORIAL_SETUP_OUTCOME_INVALID;
    form_setup_spec spec = {.text = core_str_from_cstr(text), .outcome = outcome, .reason = reason, .is_error = 1u};
    form_setup_finish(run, &spec);
}

void form_setup_missing(const form_setup_run *run, const char *text) {
    form_setup_spec spec = {.text = core_str_from_cstr(text), .outcome = EDITORIAL_SETUP_OUTCOME_NOT_FOUND,
                            .reason = FORM_SETUP_REASON_NOT_FOUND, .is_error = 1u};
    form_setup_finish(run, &spec);
}

static bool form_setup_own_address(const ev_view *view, const call_request *event) {
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    uint32_t system = event->address.system;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool form_setup_ticket_ok(const call_request *event) {
    if (event->ticket.tool != POSTING_SETUP_TOOL_RULE || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool form_setup_open_reader(form_setup_run *run, const ev_view *view) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    core_arena_init(&run->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&run->text, run->scratch->text, sizeof run->scratch->text);
    (void)core_buf_init(&run->sentence, run->scratch->sentence, sizeof run->scratch->sentence);
    return args_open(&run->args, &run->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &run->text);
}

static bool form_setup_load(form_setup_run *run, const ev_view *view) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(run->out, &room);
    run->owners = form_setup_read_owners(view);
    run->content = form_setup_read_content(view);
    run->drafting = form_setup_read_drafting(view);
    run->rules = form_setup_read_rules(view);
    if (run->scratch == NULL || room < sizeof *run->scratch) return false;
    if (run->owners == NULL || run->content == NULL || run->drafting == NULL || run->rules == NULL) return false;
    return form_setup_open_reader(run, view);
}

static const form_setup_kind *form_setup_kind_of(const form_setup_run *run) {
    core_str_t name = {0};
    if (!json_get_str(args_value(&run->args, "kind"), &name)) return NULL;
    for (size_t index = 0u; index < sizeof FORM_SETUP_KINDS / sizeof FORM_SETUP_KINDS[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(FORM_SETUP_KINDS[index].name))) return &FORM_SETUP_KINDS[index];
    }
    return NULL;
}

static void form_setup_dispatch(form_setup_run *run) {
    const form_setup_kind *kind = form_setup_kind_of(run);
    if (kind == NULL) return;
    if (!posting_setup_is_owner(run->owners, &run->call->ticket)) {
        form_setup_refuse(run, FORM_SETUP_REASON_NOT_OWNER,
                          "Refused: only an active owner may use posting setup actions.\n");
        return;
    }
    kind->apply(run);
}

void form_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    form_setup_run run;
    if (view == NULL || head == NULL || event == NULL || out == NULL || !form_setup_ticket_ok(event) ||
        !form_setup_own_address(view, event)) {
        return;
    }
    memset(&run, 0, sizeof run);
    run.call = event;
    run.out = out;
    run.now_us = head->time_us;
    if (!form_setup_load(&run, view)) return;
    form_setup_dispatch(&run);
}

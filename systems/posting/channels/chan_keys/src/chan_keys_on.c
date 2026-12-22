#include <string.h>

#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"

typedef struct chan_keys_run {
    const call_request *call;
    ev_out *out;
    chan_keys_scratch *scratch;
    const chan_keys_state *keys;
    const chan_setup_state *owners;
} chan_keys_run;

typedef struct chan_keys_ending {
    uint8_t outcome;
    uint8_t reason;
    uint8_t is_error;
    uint8_t reserved[5];
    core_str_t text;
} chan_keys_ending;

static bool chan_keys_is_mine(const ev_view *view, const call_request *event) {
    if (event->ticket.tool != CHANNELS_SETUP_TOOL_KEYS || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (event->address.system != ev_view_system(view)) return false;
    return event->address.slot == ev_view_base(view) / EV_SCOPE_KINDS && event->args_bytes <= CALL_ARGS_MAX;
}

static void chan_keys_fill_reply(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, *text);
}

static void chan_keys_send(chan_keys_run *run, const chan_keys_ending *ending) {
    rows_reply reply = {.fill = chan_keys_fill_reply, .subject = &ending->text, .is_error = ending->is_error};
    call_reply fixed;
    uint32_t tail_bytes = rows_prepare(&reply, run->call->ticket.conn, &fixed);
    unsigned char *tail;
    if (tail_bytes > CALL_REPLY_MAX) return;
    tail = chan_keys_emit_call_reply(run->out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(run->out);
}

static void chan_keys_finish(chan_keys_run *run, const chan_keys_ending *ending) {
    channels_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = CHANNELS_SETUP_TOOL_KEYS;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = CHAN_KEYS_SETTING;
    audit.outcome = ending->outcome;
    audit.reason = ending->reason;
    if (!chan_keys_emit_setup_audited(run->out, &audit)) return;
    chan_keys_send(run, ending);
}

static void chan_keys_refuse(chan_keys_run *run, uint8_t reason, const char *words) {
    chan_keys_ending ending = {.outcome = CHANNELS_SETUP_OUTCOME_REFUSED, .reason = reason, .is_error = 1u,
                               .text = core_str_from_cstr(words)};
    if (reason == CHAN_KEYS_REASON_BAD_ARGS) ending.outcome = CHANNELS_SETUP_OUTCOME_INVALID;
    chan_keys_finish(run, &ending);
}

static bool chan_keys_load(chan_keys_run *run, const ev_view *view) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(run->out, &room);
    run->keys = chan_keys_read_own(view);
    run->owners = chan_keys_read_owners(view);
    if (run->scratch != NULL && room >= sizeof *run->scratch && run->keys != NULL && run->owners != NULL) return true;
    chan_keys_refuse(run, CHAN_KEYS_REASON_UNAVAILABLE, "Refused: the key list is unavailable.\n");
    return false;
}

static bool chan_keys_may_ask(chan_keys_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_PERSON || run->call->ticket.person == 0u) {
        chan_keys_refuse(run, CHAN_KEYS_REASON_CALLER,
                         "Refused: only an active owner signed in as a person may see the key list.\n");
        return false;
    }
    if (!chan_setup_is_owner(run->owners, &run->call->ticket)) {
        chan_keys_refuse(run, CHAN_KEYS_REASON_NOT_OWNER, "Refused: only an active owner may see the key list.\n");
        return false;
    }
    return true;
}

static bool chan_keys_has_no_arguments(chan_keys_run *run, const ev_view *view) {
    core_arena_t arena;
    core_buf_t note;
    args_reader reader;
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&note, run->scratch->note, sizeof run->scratch->note);
    if (!args_open(&reader, &arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &note)) return false;
    return json_len(reader.root) == 0u;
}

static void chan_keys_answer(chan_keys_run *run) {
    chan_keys_ending ending = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED, .reason = CHAN_KEYS_REASON_OK};
    core_buf_t text;
    (void)core_buf_init(&text, run->scratch->reply, sizeof run->scratch->reply);
    chan_keys_write_list(&text, run->keys);
    if (core_buf_overflow(&text)) {
        chan_keys_refuse(run, CHAN_KEYS_REASON_UNAVAILABLE, "Refused: the key list does not fit one answer.\n");
        return;
    }
    ending.text = core_buf_str(&text);
    chan_keys_finish(run, &ending);
}

void chan_keys_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    chan_keys_run run = {.call = event, .out = out};
    (void)head;
    if (view == NULL || event == NULL || out == NULL || !chan_keys_is_mine(view, event)) return;
    if (!chan_keys_load(&run, view) || !chan_keys_may_ask(&run)) return;
    if (!chan_keys_has_no_arguments(&run, view)) {
        chan_keys_refuse(&run, CHAN_KEYS_REASON_BAD_ARGS,
                         "Refused: keys takes no arguments. Never write a key in the chat. A key written in the chat "
                         "is not used and must be replaced at the provider.\n");
        return;
    }
    chan_keys_answer(&run);
}

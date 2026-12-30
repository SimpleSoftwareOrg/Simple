#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

typedef struct chan_setup_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} chan_setup_work;

typedef void (*chan_setup_tool_fn)(chan_setup_run *run);

static const chan_setup_tool_fn CHAN_SETUP_HANDLERS[CHAN_SETUP_TOOL_COUNT] = {
    chan_setup_do_show,
    chan_setup_do_switch,
    chan_setup_do_watch,
    chan_setup_do_status,
};

static const uint8_t CHAN_SETUP_KIND_MAP[CHAN_SETUP_TOOL_COUNT] = {
    CHAN_SETUP_SET_SHOW,
    CHAN_SETUP_SET_SWITCH,
    CHAN_SETUP_SET_NONE,
    CHAN_SETUP_SET_STATUS,
};

static bool chan_setup_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool chan_setup_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool chan_setup_load_facts(const ev_view *view, ev_out *out, chan_setup_run *run) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(out, &room);
    run->facts = (chan_setup_facts){
        .owners = chan_setup_read_owners(view),
        .sync = chan_setup_read_sync(view),
        .watch = chan_setup_read_watch(view),
        .content = chan_setup_read_content(view),
    };
    if (run->scratch == NULL || room < sizeof *run->scratch) return false;
    return run->facts.owners != NULL && run->facts.sync != NULL &&
           run->facts.watch != NULL && run->facts.content != NULL;
}

static bool chan_setup_open_reader(chan_setup_work *work, const ev_view *view, chan_setup_run *run) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, run->scratch->arena);
    core_buf_start(&work->text, run->scratch->text, sizeof run->scratch->text - 1u);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool chan_setup_check_owner_gate(chan_setup_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_PERSON || run->call->ticket.person == 0u) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_CALLER,
                               "Refused: only an active owner signed in as a person may change channel settings.\n");
        return false;
    }
    if (!chan_setup_is_owner(run->facts.owners, &run->call->ticket)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_NOT_OWNER,
                               "Refused: only an active owner may use channel setup actions.\n");
        return false;
    }
    return true;
}

static bool chan_setup_person_active(const chan_setup_state *state, uint32_t person) {
    const chan_setup_person *record;
    if (state == NULL || person == 0u || person > CHAN_SETUP_PEOPLE_CAP) return false;
    record = &state->people[person - 1u];
    return record->number == person && record->active == 1u;
}

static bool chan_setup_check_status_access(chan_setup_run *run) {
    uint8_t role;
    if (run->call->ticket.caller != CALL_CALLER_PERSON || run->call->ticket.person == 0u) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_CALLER,
                               "Refused: only an active person may view channel status.\n");
        return false;
    }
    if (!chan_setup_person_active(run->facts.owners, run->call->ticket.person)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_NOT_OWNER,
                               "Refused: only an active owner or a posting reader may view channel status.\n");
        return false;
    }
    if (chan_setup_is_owner(run->facts.owners, &run->call->ticket)) return true;
    role = posting_content_role_of(run->facts.content, run->call->ticket.person);
    if (role >= POSTING_ROLE_READER) return true;
    chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_NOT_OWNER,
                           "Refused: only an active owner or a posting reader may view channel status.\n");
    return false;
}

static bool chan_setup_gate_call(const ev_view *view, chan_setup_run *run) {
    if (!chan_setup_load_facts(view, run->out, run)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_UNAVAILABLE,
                               "Refused: channel setup is unavailable; nothing was changed.\n");
        return false;
    }
    if (run->action >= CHAN_SETUP_TOOL_COUNT) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: unknown channel setup action.\n");
        return false;
    }
    run->setting = CHAN_SETUP_KIND_MAP[run->action];
    if (run->action == CHAN_SETUP_TOOL_STATUS) return chan_setup_check_status_access(run);
    return chan_setup_check_owner_gate(run);
}

void chan_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    chan_setup_work work;
    chan_setup_run run;
    if (view == NULL || event == NULL || out == NULL) return;
    if (!chan_setup_ticket_valid(event) || !chan_setup_address_own(view, event)) return;
    if (event->ticket.tool == CHANNELS_SETUP_TOOL_KEYS) return;
    memset(&run, 0, sizeof run);
    run.call = event;
    run.out = out;
    run.action = event->ticket.tool;
    if (!chan_setup_gate_call(view, &run)) return;
    run.facts.now_utc = head == NULL ? 0 : head->time_us / CORE_MICROS_PER_SECOND;
    if (!chan_setup_open_reader(&work, view, &run)) {
        chan_setup_finish_fail(&run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: arguments are not a valid JSON object.\n");
        return;
    }
    CHAN_SETUP_HANDLERS[run.action](&run);
}

void chan_setup_on_switch_agreed(const ev_view *view, const ev_head *head, const editorial_switch_agreed *event, ev_out *out) {
    const call_request call = {.ticket = {.conn = event->conn, .person = event->person, .tool = CHAN_SETUP_TOOL_SWITCH,
                                          .caller = CALL_CALLER_PERSON}};
    chan_setup_run run = {.call = &call, .out = out, .action = CHAN_SETUP_TOOL_SWITCH};
    if (!chan_setup_gate_call(view, &run)) return;
    run.facts.now_utc = head->time_us / CORE_MICROS_PER_SECOND;
    chan_setup_do_agreed(&run, event);
}

typedef struct chan_setup_setting {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t service;
} chan_setup_setting;

static bool chan_setup_still_said_on(const posting_content_state *content, uint8_t channel) {
    return content != NULL && channel <= POSTING_LAST_LOOK_CHANNELS && content->last_look.channels[channel - 1u].is_switched_off == 0u;
}

static void chan_setup_follow_setting(const ev_view *view, ev_out *out, const chan_setup_setting *now) {
    const channels_switch_set off = {.person = CHANNELS_SWITCH_BY_THE_SETTINGS, .channel = now->channel};
    const chan_sync_channel *sync = chan_sync_channel_of(chan_setup_read_sync(view), now->channel);
    bool goes_off;
    if (sync == NULL || !chan_setup_still_said_on(chan_setup_read_content(view), now->channel)) return;
    goes_off = chan_sync_is_shut(sync);
    if (chan_sync_setting_shuts(sync, now->mode, now->enabled, now->service)) goes_off = sync->switch_on != 0u;
    if (goes_off) (void)chan_setup_emit_switch_set(out, &off);
}

void chan_setup_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out) {
    const chan_setup_setting now = {.channel = event->channel, .mode = event->mode, .enabled = event->enabled};
    (void)head;
    chan_setup_follow_setting(view, out, &now);
}

void chan_setup_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out) {
    const chan_setup_setting now = {.channel = event->channel, .mode = event->mode, .enabled = event->enabled, .service = event->service};
    (void)head;
    chan_setup_follow_setting(view, out, &now);
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/access/work/access_ask/src/access_ask_glue.h"

static const acttable_row access_ask_right_rows[ACCESS_ASK_ROWS] = {
    {"people_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"teams_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"invitations_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"invite", ACTTABLE_OWNER, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"invitation_withdraw", ACTTABLE_OWNER, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_MEMBERS_INVITE_ENDED, true},
    {"person_remove", ACTTABLE_WHOSE | ACTTABLE_OWNER, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_MEMBERS_PERSON_REMOVED, true},
    {"owner_accept", ACTTABLE_OWNER, ACTTABLE_TOUCH, ACTTABLE_KEY_RIGHT_MACHINE, ACTS_NEW_OWNER, ACCESS_KIND_ACTS_ASKED, true},
    {"team_add", ACTTABLE_OWNER, ACTTABLE_TOUCH, ACTTABLE_KEY_RIGHT_MACHINE, ACTS_INTO_TEAM, ACCESS_KIND_ACTS_ASKED, true},
    {"team_take_out", ACTTABLE_WHOSE | ACTTABLE_OWNER, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_MEMBERS_TEAM_LEFT, true},
    {"passkeys_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"passkey_remove", ACTTABLE_SIGNED_IN, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_PASSKEYS_REMOVED, true},
    {"sessions_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"session_end", ACTTABLE_SIGNED_IN, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_PASSKEYS_SESSION_ENDED, true},
    {"acts_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"act_refuse", ACTTABLE_WHOSE | ACTTABLE_OWNER | ACTTABLE_TEAM, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_ACTS_ENDED, true},
    {"keys_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"openers_list", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_WORK_ANSWERED, false},
    {"opener_machine_in", ACTTABLE_OWNER, ACTTABLE_TOUCH, ACTTABLE_KEY_RIGHT_MACHINE, ACTS_MACHINE_IN, ACCESS_KIND_KEYRING_OPENER_ASKED, true},
    {"opener_take_out", ACTTABLE_OWNER, ACTTABLE_TOUCH, ACTTABLE_KEY_RIGHT_MACHINE, ACTS_MACHINE_OUT, ACCESS_KIND_ACTS_ASKED, true},
    {"opener_replace_paper", ACTTABLE_OWNER, ACTTABLE_TOUCH, ACTTABLE_KEY_RIGHT_MACHINE, ACTS_PAPER_OPENER, ACCESS_KIND_KEYRING_OPENER_ASKED, true},
    {"content_open", ACTTABLE_SIGNED_IN | ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_LOOKS_ASKED, true},
    {"owner_accept_asked", ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_ACTS_ASKED, true},
    {"team_add_asked", ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_ACTS_ASKED, true},
    {"opener_machine_in_asked", ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_KEYRING_OPENER_ASKED, true},
    {"opener_take_out_asked", ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_ACTS_ASKED, true},
    {"opener_replace_paper_asked", ACTTABLE_AGENT, ACTTABLE_NORMAL, ACTTABLE_NO_QUESTION, 0, ACCESS_KIND_KEYRING_OPENER_ASKED, true},
};

const acttable access_ask_rights = {.rows = access_ask_right_rows, .count = ACCESS_ASK_ROWS};

enum {
    ROW_OWNER_ACCEPT_ASKED = ACCESS_TOOL_COUNT,
    ROW_TEAM_ADD_ASKED,
    ROW_MACHINE_IN_ASKED,
    ROW_TAKE_OUT_ASKED,
    ROW_PAPER_REPLACE_ASKED
};

static uint16_t row_for_tool(uint16_t tool, uint32_t kind) {
    if (kind == ACTS_ASKER_PERSON) return tool;
    if (tool == ACCESS_TOOL_OWNER_ACCEPT) return ROW_OWNER_ACCEPT_ASKED;
    if (tool == ACCESS_TOOL_TEAM_ADD) return ROW_TEAM_ADD_ASKED;
    if (tool == ACCESS_TOOL_MACHINE_IN) return ROW_MACHINE_IN_ASKED;
    if (tool == ACCESS_TOOL_OPENER_TAKE_OUT) return ROW_TAKE_OUT_ASKED;
    if (tool == ACCESS_TOOL_PAPER_REPLACE) return ROW_PAPER_REPLACE_ASKED;
    return tool;
}

static uint8_t reason_to_refusal(acttable_reason reason) {
    if (reason == ACTTABLE_UNKNOWN_ASKER) return ACCESS_NOT_KNOWN;
    if (reason == ACTTABLE_NOT_FOR_PROGRAMS) return ACCESS_FOR_PEOPLE;
    if (reason == ACTTABLE_OWNERS_ONLY || reason == ACTTABLE_NOT_YOURS) return ACCESS_OWNERS_ONLY;
    if (reason == ACTTABLE_NOT_OF_THIS_TEAM) return ACCESS_NOT_THERE;
    return ACCESS_NOT_POSSIBLE;
}

static acttable_facts facts_for_act(const access_ask_run *run) {
    acttable_facts facts = {0};
    const acts_open *act = acts_of(run->facts.waiting, run->wish.number);
    uint32_t person = run->asker.person;
    if (act == NULL || person == 0u) return facts;
    if (act->asker == person || (act->kind != ACTS_NEW_VERSION && act->whose == person)) facts.whose = person;
    if (act->kind == ACTS_NEW_VERSION) facts.team = access_ask_in_team(&run->facts, person, act->whose);
    return facts;
}

static acttable_facts facts_for_call(const access_ask_run *run) {
    uint16_t tool = run->call->ticket.tool;
    if (tool == ACCESS_TOOL_PERSON_REMOVE || tool == ACCESS_TOOL_TEAM_TAKE_OUT) {
        return (acttable_facts){.whose = run->wish.first};
    }
    if (tool == ACCESS_TOOL_ACT_REFUSE) return facts_for_act(run);
    return (acttable_facts){0};
}

acttable_asker access_ask_who(const access_ask_facts *facts, const call_request *call) {
    bool is_person = call->ticket.caller == CALL_CALLER_PERSON;
    acttable_asker asker = {
        .kind = is_person ? ACTS_ASKER_PERSON : ACTS_ASKER_AGENT,
        .token = !is_person,
    };
    const people_person *person = call->ticket.person == 0u ? NULL : access_ask_person(facts, call->ticket.person);
    if (person == NULL) return asker;
    asker.person = person->person;
    asker.owner = person->owner != 0u;
    return asker;
}

uint8_t access_ask_refused_right(const access_ask_run *run) {
    uint16_t index = row_for_tool(run->call->ticket.tool, run->asker.kind);
    acttable_facts facts = facts_for_call(run);
    acttable_answer answer = acttable_may(&access_ask_right_rows[index], &run->asker, &facts);
    if (answer.verdict != ACTTABLE_NO) return ACCESS_NOT_REFUSED;
    return reason_to_refusal(answer.reason);
}

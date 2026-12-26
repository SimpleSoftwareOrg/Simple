#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/access/work/access_ask/tests/access_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEADER_BYTES = 48,
    TAIL_CAP = 512,
    MAX_FIELDS = 4,
    INT_KIND_COUNT = 8,
    PUBLIC_KIND_COUNT = 12,
    OPENER_WHY_COUNT = 9,
    CONTENT_WHY_COUNT = 10
};

typedef struct fuzz_field {
    uint8_t kind;
    int64_t value;
} fuzz_field;

typedef struct model_result {
    const char *error;
    uint64_t number;
    uint32_t first;
    uint32_t second;
} model_result;

typedef struct fuzz_case {
    call_request call;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool envelope_good;
    bool structured;
    uint8_t mode;
    uint8_t extra;
    fuzz_field fields[MAX_FIELDS];
} fuzz_case;

typedef struct int_spec {
    const char *name;
    const char *missing;
    const char *wrong;
    int64_t low;
    int64_t high;
    bool is_number;
} int_spec;

static const int_spec spec_after = {"after", NULL, "after must be an integer from 0 to 9223372036854775807", 0, INT64_MAX, true};
static const int_spec spec_invitation = {"invitation", "invitation is required", "invitation must be an integer from 1 to 4294967295", 1, UINT32_MAX, false};
static const int_spec spec_person = {"person", "person is required", "person must be an integer from 1 to 4294967295", 1, UINT32_MAX, false};
static const int_spec spec_project = {"project", "project is required", "project must be an integer from 1 to 4294967295", 1, UINT32_MAX, false};
static const int_spec spec_passkey = {"passkey", "passkey is required", "passkey must be an integer from 1 to 4294967295", 1, UINT32_MAX, false};
static const int_spec spec_session = {"session", "session is required", "session must be an integer from 1 to 4294967295", 1, UINT32_MAX, false};
static const int_spec spec_act = {"act", "act is required", "act must be an integer from 1 to 9223372036854775807", 1, INT64_MAX, true};
static const int_spec spec_machine = {"machine", "machine is required", "machine must be an integer from 0 to 65535", 0, UINT16_MAX, false};
static const int_spec spec_opener = {"opener", "opener is required", "opener must be an integer from 1 to 32", 1, 32, false};
static const int_spec spec_event = {"event", "event is required", "event must be an integer from 1 to 9223372036854775807", 1, INT64_MAX, true};
static const int_spec spec_system = {"system", "system is required", "system must be an integer from 1 to 16", 1, 16, false};
static const int_spec spec_kind = {"kind", NULL, "kind must be an integer from 0 to 65534", 0, 65534, false};

static const int_spec *const single_specs[ACCESS_TOOL_COUNT] = {
    &spec_after, &spec_after, NULL, NULL, &spec_invitation, &spec_person, &spec_person,
    NULL, NULL, NULL, &spec_passkey, NULL, &spec_session, &spec_after,
    &spec_act, &spec_after, NULL, NULL, NULL, NULL, NULL,
};

static const char *const public_literals[PUBLIC_KIND_COUNT] = {
    NULL, "\"age1pq1abc\"", "\"age1pq109z\"", "\"age1abc\"", "\"age1pq1\"", "\"age1abcd\"",
    "\"age1pq2a\"", "\"age1pq1A\"", "\"age1pq1_\"", "1", "null", "true",
};
static const char *const opener_why_literals[OPENER_WHY_COUNT] = {
    NULL, "\"gone\"", "\"stolen\"", "\"lost\"", "\"\"", "1", "null", "true", "1.5",
};
static const char *const content_why_literals[CONTENT_WHY_COUNT] = {
    NULL, "\"find\"", "\"complaint\"", "\"check\"", "\"lost\"", "\"\"", "1", "null", "true", "1.5",
};

static const char *const public_error = "public_part must be age1pq1 and then small letters and digits, at most 2560 bytes";
static const char *const opener_why_error = "why must be gone or stolen";
static const char *const content_why_error = "why must be find, complaint or check";

static void require(bool holds) {
    if (!holds) abort();
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_MAX) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static void shape_envelope(call_request *call, uint8_t selector) {
    call->ticket.tool = (uint16_t)(call->ticket.tool % ACCESS_TOOL_COUNT);
    call->ticket.caller = (uint8_t)(1u + (call->ticket.caller % CALL_CALLER_MAX));
    call->ticket.person = (uint32_t)(selector % 6u);
    call->ticket.reserved = 0;
    call->address.system = (uint16_t)(1u + (call->address.system % CALL_SYSTEM_MAX));
    call->address.slot = (uint16_t)(1u + (call->address.slot % CALL_SLOT_MAX));
}

static int64_t pick_extreme(uint8_t selector) {
    static const int64_t picks[] = {-1, 0, 1, 2, 3, 4, 5, 15, 32, 33, 70, 90, 65534, 65535, 65536,
                                    INT64_MAX, INT64_MIN, UINT32_MAX, (int64_t)UINT32_MAX + 1};
    return picks[selector % (sizeof picks / sizeof picks[0])];
}

static void append_member(char *json, size_t cap, const char *name, const char *value) {
    size_t used = strlen(json);
    if (used >= cap) return;
    (void)snprintf(json + used, cap - used, "%s\"%s\":%s", used > 1u ? "," : "", name, value);
}

static void render_int(char *buf, size_t cap, const fuzz_field *field) {
    static const char *const literals[INT_KIND_COUNT] = {
        NULL, NULL, "\"1\"", "null", "true", "1.5", "9223372036854775808", "18446744073709551616",
    };
    if (field->kind == 1u) {
        (void)snprintf(buf, cap, "%lld", (long long)field->value);
    } else if (field->kind >= 2u && field->kind < INT_KIND_COUNT) {
        (void)snprintf(buf, cap, "%s", literals[field->kind]);
    }
}

static void append_int(char *json, size_t cap, const char *name, const fuzz_field *field) {
    static char text[40];
    if (field->kind == 0u) return;
    render_int(text, sizeof text, field);
    append_member(json, cap, name, text);
}

static void append_choice(char *json, size_t cap, const char *name, const char *literal) {
    if (literal != NULL) append_member(json, cap, name, literal);
}

static void normalize_kinds(fuzz_case *current) {
    uint16_t tool = current->call.ticket.tool;
    for (uint32_t idx = 0; idx < MAX_FIELDS; idx++) current->fields[idx].kind %= INT_KIND_COUNT;
    if (tool == 17 || tool == 19) current->fields[1].kind %= PUBLIC_KIND_COUNT;
    if (tool == 18) current->fields[1].kind %= OPENER_WHY_COUNT;
    if (tool == 20) current->fields[3].kind %= CONTENT_WHY_COUNT;
}

static void format_members_first(char *json, size_t cap, const fuzz_case *current) {
    uint16_t tool = current->call.ticket.tool;
    const int_spec *spec = single_specs[tool];
    if (spec != NULL) {
        append_int(json, cap, spec->name, &current->fields[0]);
        return;
    }
    if (tool == 7 || tool == 8) {
        append_int(json, cap, "person", &current->fields[0]);
        append_int(json, cap, "project", &current->fields[1]);
    }
}

static void format_members_second(char *json, size_t cap, const fuzz_case *current) {
    uint16_t tool = current->call.ticket.tool;
    if (tool == 17) {
        append_int(json, cap, "machine", &current->fields[0]);
        append_choice(json, cap, "public_part", public_literals[current->fields[1].kind]);
    } else if (tool == 18) {
        append_int(json, cap, "opener", &current->fields[0]);
        append_choice(json, cap, "why", opener_why_literals[current->fields[1].kind]);
    } else if (tool == 19) {
        append_int(json, cap, "opener", &current->fields[0]);
        append_choice(json, cap, "public_part", public_literals[current->fields[1].kind]);
    } else if (tool == 20) {
        append_int(json, cap, "event", &current->fields[0]);
        append_int(json, cap, "system", &current->fields[1]);
        append_int(json, cap, "kind", &current->fields[2]);
        append_choice(json, cap, "why", content_why_literals[current->fields[3].kind]);
    }
}

static void build_structured(fuzz_case *current, const uint8_t *data) {
    static char json[TAIL_CAP];
    current->extra = data[33] % 3u;
    for (uint32_t idx = 0; idx < MAX_FIELDS; idx++) {
        current->fields[idx].kind = data[34u + idx];
        current->fields[idx].value = pick_extreme(data[38u + idx]);
    }
    normalize_kinds(current);
    (void)snprintf(json, sizeof json, "{");
    if (current->extra == 1u) append_member(json, sizeof json, "x", "1");
    format_members_first(json, sizeof json, current);
    format_members_second(json, sizeof json, current);
    if (current->extra == 2u) append_member(json, sizeof json, "y", "[1]");
    (void)snprintf(json + strlen(json), sizeof json - strlen(json), "}");
    current->tail_bytes = strlen(json) & UINT32_MAX;
    memcpy(current->tail, json, current->tail_bytes);
    current->call.args_bytes = current->tail_bytes;
}

static const char *unknown_text(uint16_t tool) {
    static const char *const texts[ACCESS_TOOL_COUNT] = {
        "unknown argument; the argument is after",
        "unknown argument; the argument is after",
        "unknown argument; this takes none",
        "unknown argument; this takes none",
        "unknown argument; the argument is invitation",
        "unknown argument; the argument is person",
        "unknown argument; the argument is person",
        "unknown argument; the arguments are person and project",
        "unknown argument; the arguments are person and project",
        "unknown argument; this takes none",
        "unknown argument; the argument is passkey",
        "unknown argument; this takes none",
        "unknown argument; the argument is session",
        "unknown argument; the argument is after",
        "unknown argument; the argument is act",
        "unknown argument; the argument is after",
        "unknown argument; this takes none",
        "unknown argument; the arguments are machine and public_part",
        "unknown argument; the arguments are opener and why",
        "unknown argument; the arguments are opener and public_part",
        "unknown argument; the arguments are event, system, kind and why",
    };
    return texts[tool];
}

static bool model_int(const int_spec *spec, const fuzz_field *field, uint64_t *out, const char **err) {
    if (field->kind == 0u) {
        if (spec->missing == NULL) return true;
        *err = spec->missing;
        return false;
    }
    if (field->kind != 1u || field->value < spec->low || field->value > spec->high) {
        *err = spec->wrong;
        return false;
    }
    *out = (uint64_t)field->value;
    return true;
}

static bool model_public(uint8_t kind, const char **err) {
    if (kind == 0u) *err = "public_part is required";
    else if (kind == 1u || kind == 2u) return true;
    else *err = public_error;
    return false;
}

static bool model_opener_why(uint8_t kind, const char **err) {
    if (kind == 0u) *err = "why is required";
    else if (kind == 1u || kind == 2u) return true;
    else *err = opener_why_error;
    return false;
}

static bool model_content_why(uint8_t kind, const char **err) {
    if (kind == 0u) *err = "why is required";
    else if (kind >= 1u && kind <= 3u) return true;
    else *err = content_why_error;
    return false;
}

static void model_first(const fuzz_case *current, model_result *res) {
    uint16_t tool = current->call.ticket.tool;
    const int_spec *spec = single_specs[tool];
    uint64_t first = 0;
    uint64_t second = 0;
    if (spec != NULL) {
        if (spec->is_number) (void)model_int(spec, &current->fields[0], &res->number, &res->error);
        else if (model_int(spec, &current->fields[0], &first, &res->error)) res->first = first & UINT32_MAX;
        return;
    }
    if (tool != 7 && tool != 8) return;
    if (model_int(&spec_person, &current->fields[0], &first, &res->error)) {
        (void)model_int(&spec_project, &current->fields[1], &second, &res->error);
    }
    res->first = first & UINT32_MAX;
    res->second = second & UINT32_MAX;
}

static void model_content(const fuzz_case *current, model_result *res) {
    uint64_t unused = 0;
    if (!model_int(&spec_event, &current->fields[0], &res->number, &res->error)) return;
    if (!model_int(&spec_system, &current->fields[1], &unused, &res->error)) return;
    if (!model_int(&spec_kind, &current->fields[2], &unused, &res->error)) return;
    (void)model_content_why(current->fields[3].kind, &res->error);
}

static void model_second(const fuzz_case *current, model_result *res) {
    uint16_t tool = current->call.ticket.tool;
    uint64_t first = 0;
    if (tool == 17) {
        if (model_int(&spec_machine, &current->fields[0], &first, &res->error)) {
            (void)model_public(current->fields[1].kind, &res->error);
        }
    } else if (tool == 18) {
        if (model_int(&spec_opener, &current->fields[0], &first, &res->error)) {
            (void)model_opener_why(current->fields[1].kind, &res->error);
        }
    } else if (tool == 19) {
        if (model_int(&spec_opener, &current->fields[0], &first, &res->error)) {
            (void)model_public(current->fields[1].kind, &res->error);
        }
    } else if (tool == 20) {
        model_content(current, res);
    }
    if (tool >= 17 && tool <= 19) res->first = first & UINT32_MAX;
}

static model_result model_arguments(const fuzz_case *current) {
    model_result res = {0};
    if (current->extra != 0u) {
        res.error = unknown_text(current->call.ticket.tool);
        return res;
    }
    if (current->call.ticket.tool <= 16) model_first(current, &res);
    else model_second(current, &res);
    if (res.error != NULL) {
        res.number = 0;
        res.first = 0;
        res.second = 0;
    }
    return res;
}

static bool agent_allowed_kind(uint16_t kind) {
    return kind == ACCESS_KIND_ACTS_ASKED || kind == ACCESS_KIND_KEYRING_OPENER_ASKED || kind == ACCESS_KIND_LOOKS_ASKED;
}

static void check_second_output(const fuzz_case *current, const access_answered *answer, const access_ask_book_slot *slot) {
    bool expects_extra = answer->outcome == ACCESS_DONE || answer->outcome == ACCESS_WAITS;
    require(expects_extra);
    require(slot->kind != ACCESS_KIND_ACTS_AGREED);
    require(slot->kind != ACCESS_KIND_ACTS_ACCEPTED);
    if (current->call.ticket.caller != CALL_CALLER_PERSON) require(agent_allowed_kind(slot->kind));
}

static void check_books_equal(const access_ask_book *first, const access_ask_book *second) {
    require(first->reserves == second->reserves);
    require(first->commits == second->commits);
    for (uint32_t index = 0; index < first->reserves && index < ACCESS_ASK_BENCH_OUTS; index++) {
        require(first->slots[index].kind == second->slots[index].kind);
        require(first->slots[index].len == second->slots[index].len);
        require(memcmp(first->slots[index].bytes, second->slots[index].bytes, first->slots[index].len) == 0);
    }
}

static void check_model(const fuzz_case *current, const access_answered *answer, const unsigned char *tail) {
    model_result expected = model_arguments(current);
    require(answer->outcome != ACCESS_BROKEN);
    if (expected.error != NULL) {
        require(answer->outcome == ACCESS_BAD_ARGUMENTS);
        require(answer->refusal == ACCESS_NOT_REFUSED);
        require(answer->number == 0u && answer->first == 0u && answer->second == 0u);
        require(answer->text_bytes == strlen(expected.error));
        require(memcmp(tail, expected.error, answer->text_bytes) == 0);
        return;
    }
    require(answer->outcome != ACCESS_BAD_ARGUMENTS);
    require(answer->text_bytes == 0u);
    require(answer->first == expected.first);
    require(answer->second == expected.second);
    if (answer->outcome != ACCESS_OPEN_ALREADY) require(answer->number == expected.number);
}

static void check_broken(const access_answered *answer) {
    require(answer->text_bytes == 0u && answer->refusal == ACCESS_NOT_REFUSED);
    require(answer->number == 0u && answer->first == 0u && answer->second == 0u);
}

static void check_answer_slot(const fuzz_case *current, const access_ask_book_slot *slot, access_answered *answer) {
    require(slot->kind == ACCESS_KIND_WORK_ANSWERED);
    require(slot->len >= sizeof *answer);
    memcpy(answer, slot->bytes, sizeof *answer);
    require(slot->len == sizeof *answer + answer->text_bytes);
    require(memcmp(&answer->call, &current->call, sizeof answer->call) == 0);
    if (answer->text_bytes > 0u) require(answer->outcome == ACCESS_BAD_ARGUMENTS);
    if (answer->outcome == ACCESS_BROKEN) check_broken(answer);
}

static void check_result(const fuzz_case *current, const access_ask_book *book) {
    access_answered answer;
    bool expects_extra = false;
    if (!current->envelope_good) {
        require(book->reserves == 0u && book->commits == 0u);
        return;
    }
    require(book->reserves == 1u || book->reserves == 2u);
    check_answer_slot(current, &book->slots[0], &answer);
    if (current->structured) check_model(current, &answer, book->slots[0].bytes + sizeof answer);
    expects_extra = answer.outcome == ACCESS_DONE || answer.outcome == ACCESS_WAITS;
    require(book->reserves == (expects_extra ? 2u : 1u));
    if (book->reserves == 2u) check_second_output(current, &answer, &book->slots[1]);
}

static void build_case(fuzz_case *current, const uint8_t *data, size_t size) {
    memset(current, 0, sizeof *current);
    memcpy(&current->call, data, sizeof current->call);
    current->mode = data[32];
    current->structured = (current->mode & 2u) != 0u;
    if (current->structured || (current->mode & 1u) != 0u) shape_envelope(&current->call, current->mode);
    if (current->structured) {
        build_structured(current, data);
    } else {
        size_t rest = size - HEADER_BYTES;
        current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
        if (current->tail_bytes > 0u) memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
        if ((current->mode & 1u) != 0u) current->call.args_bytes = current->tail_bytes;
    }
    current->envelope_good = envelope_holds(&current->call);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    static access_ask_book first;
    static access_ask_book second;
    access_ask_scene scene;
    if (size < HEADER_BYTES) return 0;
    access_ask_bench_reset();
    build_case(&current, data, size);
    scene = (access_ask_scene){
        .tail = current.tail,
        .tail_bytes = current.tail_bytes,
        .time_us = (current.mode & 4u) != 0u ? INT64_MIN : ACCESS_ASK_BENCH_T0,
        .with_scratch = true,
        .missing = ACCESS_ASK_BENCH_MISSING_NONE,
    };
    require(access_ask_bench_direct(&scene, &current.call, &first));
    require(access_ask_bench_direct(&scene, &current.call, &second));
    check_books_equal(&first, &second);
    check_result(&current, &first);
    return 0;
}

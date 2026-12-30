#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/access/work/access_ask/src/access_ask_glue.h"

enum { PUBLIC_PART_LEAST = 8, PUBLIC_PREFIX_BYTES = 7 };

static const char *const no_names[] = {NULL};
static const char *const after_names[] = {"after"};
static const char *const invitation_names[] = {"invitation"};
static const char *const person_names[] = {"person"};
static const char *const team_names[] = {"person", "project"};
static const char *const passkey_names[] = {"passkey"};
static const char *const session_names[] = {"session"};
static const char *const act_names[] = {"act"};
static const char *const machine_in_names[] = {"machine", "public_part"};
static const char *const opener_out_names[] = {"opener", "why"};
static const char *const paper_names[] = {"opener", "public_part"};
static const char *const content_names[] = {"event", "system", "kind", "why"};

static const args_keys no_keys = {.names = no_names, .count = 0, .echo = ARGS_ECHO_NONE,
                                  .before = "unknown argument; this takes none", .after = ""};
static const args_keys after_keys = {.names = after_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                     .before = "unknown argument; the argument is after", .after = ""};
static const args_keys invitation_keys = {.names = invitation_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                          .before = "unknown argument; the argument is invitation", .after = ""};
static const args_keys person_keys = {.names = person_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                      .before = "unknown argument; the argument is person", .after = ""};
static const args_keys team_keys = {.names = team_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                    .before = "unknown argument; the arguments are person and project", .after = ""};
static const args_keys passkey_keys = {.names = passkey_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                       .before = "unknown argument; the argument is passkey", .after = ""};
static const args_keys session_keys = {.names = session_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                       .before = "unknown argument; the argument is session", .after = ""};
static const args_keys act_keys = {.names = act_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                   .before = "unknown argument; the argument is act", .after = ""};
static const args_keys machine_in_keys = {.names = machine_in_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                          .before = "unknown argument; the arguments are machine and public_part",
                                          .after = ""};
static const args_keys opener_out_keys = {.names = opener_out_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                          .before = "unknown argument; the arguments are opener and why", .after = ""};
static const args_keys paper_keys = {.names = paper_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                     .before = "unknown argument; the arguments are opener and public_part",
                                     .after = ""};
static const args_keys content_keys = {.names = content_names, .count = 4, .echo = ARGS_ECHO_NONE,
                                       .before = "unknown argument; the arguments are event, system, kind and why",
                                       .after = ""};

static const args_field person_field = {.name = "person", .missing = "person is required",
                                        .wrong = "person must be an integer from 1 to 4294967295",
                                        .low = 1, .high = UINT32_MAX};
static const args_field project_field = {.name = "project", .missing = "project is required",
                                         .wrong = "project must be an integer from 1 to 4294967295",
                                         .low = 1, .high = UINT32_MAX};
static const args_field invitation_field = {.name = "invitation", .missing = "invitation is required",
                                            .wrong = "invitation must be an integer from 1 to 4294967295",
                                            .low = 1, .high = UINT32_MAX};
static const args_field passkey_field = {.name = "passkey", .missing = "passkey is required",
                                         .wrong = "passkey must be an integer from 1 to 4294967295",
                                         .low = 1, .high = UINT32_MAX};
static const args_field session_field = {.name = "session", .missing = "session is required",
                                         .wrong = "session must be an integer from 1 to 4294967295",
                                         .low = 1, .high = UINT32_MAX};
static const args_field act_field = {.name = "act", .missing = "act is required",
                                     .wrong = "act must be an integer from 1 to 9223372036854775807",
                                     .low = 1, .high = INT64_MAX};
static const args_field event_field = {.name = "event", .missing = "event is required",
                                       .wrong = "event must be an integer from 1 to 9223372036854775807",
                                       .low = 1, .high = INT64_MAX};
static const args_field after_field = {.name = "after", .missing = NULL,
                                       .wrong = "after must be an integer from 0 to 9223372036854775807",
                                       .low = 0, .high = INT64_MAX};
static const args_field machine_field = {.name = "machine", .missing = "machine is required",
                                         .wrong = "machine must be an integer from 0 to 65535",
                                         .low = 0, .high = UINT16_MAX};
static const args_field opener_field = {.name = "opener", .missing = "opener is required",
                                        .wrong = "opener must be an integer from 1 to 32",
                                        .low = 1, .high = KEYRING_OPENERS_MOST};
static const args_field system_field = {.name = "system", .missing = "system is required",
                                        .wrong = "system must be an integer from 1 to 16",
                                        .low = 1, .high = CALL_SYSTEM_MAX};
static const args_field kind_field = {.name = "kind", .missing = NULL,
                                      .wrong = "kind must be an integer from 0 to 65534",
                                      .low = 0, .high = LOOKS_KIND_MOST};
static const args_field public_field = {
    .name = "public_part", .missing = "public_part is required",
    .wrong = "public_part must be age1pq1 and then small letters and digits, at most 2560 bytes"};
static const args_field opener_why_field = {.name = "why", .missing = "why is required",
                                            .wrong = "why must be gone or stolen"};
static const args_field content_why_field = {.name = "why", .missing = "why is required",
                                             .wrong = "why must be find, complaint or check"};

static bool is_lower_or_digit(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
}

static bool valid_public_part(core_str_t text) {
    if (text.ptr == NULL || text.len < PUBLIC_PART_LEAST || text.len > KEYRING_PUBLIC_MOST) return false;
    if (memcmp(text.ptr, "age1pq1", PUBLIC_PREFIX_BYTES) != 0) return false;
    for (size_t index = PUBLIC_PREFIX_BYTES; index < text.len; index++) {
        if (!is_lower_or_digit((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static void read_public_part(args_reader *reader, core_str_t *target) {
    core_str_t text = {NULL, 0};
    if (args_string(reader, &public_field, &text) != ARGS_GIVEN) return;
    if (!valid_public_part(text)) {
        args_fail(reader, public_field.wrong);
        return;
    }
    *target = text;
}

static void read_u32(args_reader *reader, const args_field *field, uint32_t *target) {
    uint64_t value = 0;
    if (args_u64(reader, field, &value) != ARGS_GIVEN) return;
    if (!core_narrow_u32(value, target)) args_fail(reader, field->wrong);
}

static void read_u16_optional(args_reader *reader, const args_field *field, uint16_t *target) {
    uint64_t value = 0;
    if (args_u64(reader, field, &value) != ARGS_GIVEN) return;
    if (!core_narrow_u16(value, target)) args_fail(reader, field->wrong);
}

static void read_opener_why(args_reader *reader, uint8_t *target) {
    core_str_t text = {NULL, 0};
    if (args_string(reader, &opener_why_field, &text) != ARGS_GIVEN) return;
    if (core_str_eq(text, core_str_from_cstr("gone"))) *target = KEYRING_GONE;
    else if (core_str_eq(text, core_str_from_cstr("stolen"))) *target = KEYRING_STOLEN;
    else args_fail(reader, opener_why_field.wrong);
}

static void read_content_why(args_reader *reader, uint8_t *target) {
    core_str_t text = {NULL, 0};
    if (args_string(reader, &content_why_field, &text) != ARGS_GIVEN) return;
    if (core_str_eq(text, core_str_from_cstr("find"))) *target = LOOKS_FIND;
    else if (core_str_eq(text, core_str_from_cstr("complaint"))) *target = LOOKS_COMPLAINT;
    else if (core_str_eq(text, core_str_from_cstr("check"))) *target = LOOKS_CHECK;
    else args_fail(reader, content_why_field.wrong);
}

static void read_none(args_reader *reader, access_ask_wish *wish) {
    (void)wish;
    args_known(reader, &no_keys);
}

static void read_after(args_reader *reader, access_ask_wish *wish) {
    uint64_t value = 0;
    args_known(reader, &after_keys);
    if (args_u64(reader, &after_field, &value) == ARGS_GIVEN) wish->number = value;
}

static void read_invitation(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &invitation_keys);
    read_u32(reader, &invitation_field, &wish->first);
}

static void read_person(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &person_keys);
    read_u32(reader, &person_field, &wish->first);
}

static void read_team(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &team_keys);
    read_u32(reader, &person_field, &wish->first);
    read_u32(reader, &project_field, &wish->second);
}

static void read_passkey(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &passkey_keys);
    read_u32(reader, &passkey_field, &wish->first);
}

static void read_session(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &session_keys);
    read_u32(reader, &session_field, &wish->first);
}

static void read_act(args_reader *reader, access_ask_wish *wish) {
    uint64_t value = 0;
    args_known(reader, &act_keys);
    if (args_u64(reader, &act_field, &value) == ARGS_GIVEN) wish->number = value;
}

static void read_machine_in(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &machine_in_keys);
    read_u32(reader, &machine_field, &wish->first);
    read_public_part(reader, &wish->public_part);
}

static void read_opener_out(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &opener_out_keys);
    read_u32(reader, &opener_field, &wish->first);
    read_opener_why(reader, &wish->why);
}

static void read_paper(args_reader *reader, access_ask_wish *wish) {
    args_known(reader, &paper_keys);
    read_u32(reader, &opener_field, &wish->first);
    read_public_part(reader, &wish->public_part);
}

static void read_content(args_reader *reader, access_ask_wish *wish) {
    uint64_t value = 0;
    args_known(reader, &content_keys);
    if (args_u64(reader, &event_field, &value) == ARGS_GIVEN) wish->number = value;
    read_u16_optional(reader, &system_field, &wish->system);
    read_u16_optional(reader, &kind_field, &wish->kind);
    read_content_why(reader, &wish->why);
}

static const access_ask_read_fn access_ask_readers[ACCESS_TOOL_COUNT] = {
    read_after, read_after, read_none, read_none, read_invitation, read_person, read_person,
    read_team, read_team, read_none, read_passkey, read_none, read_session, read_after,
    read_act, read_after, read_none, read_machine_in, read_opener_out, read_paper, read_content,
};

void access_ask_read_arguments(args_reader *reader, uint16_t tool, access_ask_wish *wish) {
    *wish = (access_ask_wish){0};
    if (tool >= ACCESS_TOOL_COUNT) {
        args_fail(reader, "unknown tool");
        return;
    }
    access_ask_readers[tool](reader, wish);
}

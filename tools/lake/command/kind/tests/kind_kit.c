#include "tools/lake/command/kind/tests/kind_kit.h"

static command_scan scan;
static char written[COMMAND_KIND_BYTES + 1];

const char *kind_of_bytes(const char *text, size_t length) {
    static const core_str_t names[] = {{"lane.sh", 7}, {"queue", 5}};
    static const command_words pass = {names, 2};
    const core_str_t command = {text, length};
    core_buf_t kind;
    if (!core_buf_init(&kind, written, sizeof written)) return "no buffer";
    return command_kind(&scan, &pass, command, &kind) ? written : "refused";
}

const char *kind_of(const char *text) {
    const core_str_t command = core_str_from_cstr(text);
    return kind_of_bytes(command.ptr, command.len);
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootsetup.h"

enum { TEXT_FIRST_BYTE = 0x21, TEXT_LAST_BYTE = 0x7E };

typedef enum { WORKER_FINE = 0, WORKER_UNSET, WORKER_MALFORMED, WORKER_IS_READER, WORKER_IS_TWIN } worker_fault;

static const char DESK_SETTING[] = "ACCESS_DESK_CLIENT_ID";
static const char INBOX_SETTING[] = "ACCESS_INBOX_CLIENT_ID";
static const char NO_WORKER[] = ", so this worker does not exist";

bool root_text_ok(core_str_t value, size_t max_len) {
    if (value.len == 0 || value.len > max_len) return false;
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte < TEXT_FIRST_BYTE || byte > TEXT_LAST_BYTE) return false;
    }
    return true;
}

static const char *fault_text(worker_fault fault) {
    switch (fault) {
    case WORKER_UNSET:
        return " is not set";
    case WORKER_MALFORMED:
        return " must be given once, with 1 to 128 printable ASCII characters";
    case WORKER_IS_READER:
        return " equals ACCESS_READER_CLIENT_ID";
    default:
        return " equals the setting of the other worker";
    }
}

static worker_fault fault_of(core_str_t own, core_str_t twin, core_str_t reader) {
    if (own.ptr == NULL) return WORKER_UNSET;
    if (!root_text_ok(own, EDGETOKEN_AUDIENCE_MAX)) return WORKER_MALFORMED;
    if (reader.len > 0 && core_str_eq(own, reader)) return WORKER_IS_READER;
    return twin.ptr != NULL && core_str_eq(own, twin) ? WORKER_IS_TWIN : WORKER_FINE;
}

static bool worker_exists(const root_crew *crew, const char *setting, worker_fault fault) {
    core_buf_t line;
    if (fault == WORKER_FINE) return true;
    root_line_open(crew, &line);
    root_line_put(&line, setting);
    root_line_put(&line, fault_text(fault));
    root_line_put(&line, NO_WORKER);
    root_line_say(crew, &line, fault != WORKER_UNSET);
    return false;
}

static core_str_t keep_worker(char *into, core_str_t value) {
    if (value.len > EDGETOKEN_AUDIENCE_MAX) return (core_str_t){NULL, 0};
    memcpy(into, value.ptr, value.len);
    return (core_str_t){into, value.len};
}

void root_workers_take(const root_crew *crew) {
    root_access *access = &crew->memory->access;
    core_str_t reader = access->edge.reader_client_id;
    core_str_t desk;
    core_str_t inbox;
    access->edge.desk_client_id = (core_str_t){NULL, 0};
    access->edge.inbox_client_id = (core_str_t){NULL, 0};
    if (!access->workers_wanted) return;
    desk = secrets_local(&crew->memory->store, core_str_from_cstr(DESK_SETTING));
    inbox = secrets_local(&crew->memory->store, core_str_from_cstr(INBOX_SETTING));
    if (worker_exists(crew, DESK_SETTING, fault_of(desk, inbox, reader))) {
        access->edge.desk_client_id = keep_worker(access->desk, desk);
    }
    if (worker_exists(crew, INBOX_SETTING, fault_of(inbox, desk, reader))) {
        access->edge.inbox_client_id = keep_worker(access->inbox, inbox);
    }
}

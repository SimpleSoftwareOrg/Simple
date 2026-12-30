#include <string.h>

#include "lib/sim/uiline/src/uiline_internal.h"

static uint32_t place_of(const uiline *line, uint64_t person) {
    uint32_t place = 0;
    if (line == NULL || person == 0) return UILINE_CONNS;
    while (place < UILINE_CONNS && (line->conns[place].person != person || line->conns[place].left)) place++;
    return place;
}

static uiline_conn *find(uiline *line, uint64_t person) {
    uint32_t place = place_of(line, person);
    return place < UILINE_CONNS ? &line->conns[place] : NULL;
}

static uiline_conn *free_place(uiline *line) {
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        if (line->conns[index].person == 0) return &line->conns[index];
    }
    return NULL;
}

uiline_rc uiline_connect(uiline *line, const char *path, uint64_t *person) {
    const uiline_file *file = uiline_file_of(line, path);
    uiline_conn *conn;
    if (line == NULL || path == NULL || person == NULL) return UILINE_ARG;
    if (!uiline_listens(line, file)) return UILINE_REFUSED;
    conn = free_place(line);
    if (conn == NULL) return UILINE_FULL;
    memset(conn, 0, sizeof *conn);
    line->persons++;
    conn->person = line->persons;
    conn->sock = file->sock;
    *person = conn->person;
    return UILINE_OK;
}

uiline_rc uiline_write(uiline *line, uint64_t person, const void *bytes, uint32_t len) {
    uiline_conn *conn = find(line, person);
    if (conn == NULL || bytes == NULL || len == 0 || len > UILINE_RING_BYTES) return UILINE_ARG;
    if (conn->ended) return UILINE_ENDED;
    if (len > UILINE_RING_BYTES - conn->said.len) return UILINE_FULL;
    uiline_ring_put(&conn->said, bytes, len);
    return UILINE_OK;
}

static uiline_rc no_line(const uiline_conn *conn, uiline_text *text) {
    text->len = conn->told.len;
    if (conn->ended) return UILINE_ENDED;
    return conn->told.len == UILINE_RING_BYTES ? UILINE_ENDLESS : UILINE_NONE;
}

uiline_rc uiline_take(uiline *line, uint64_t person, uiline_text *text) {
    uiline_conn *conn = find(line, person);
    uint32_t len;
    if (conn == NULL || text == NULL || text->bytes == NULL) return UILINE_ARG;
    text->len = 0;
    if (conn->stopped) return UILINE_STOPPED;
    len = uiline_ring_line(&conn->told);
    if (len == UINT32_MAX) return no_line(conn, text);
    text->len = len;
    if (len > text->cap) return UILINE_SMALL;
    uiline_ring_take(&conn->told, text->bytes, len);
    uiline_ring_skip(&conn->told, 1);
    return UILINE_OK;
}

uiline_rc uiline_stop(uiline *line, uint64_t person, bool stopped) {
    uiline_conn *conn = find(line, person);
    if (conn == NULL) return UILINE_ARG;
    conn->stopped = stopped;
    return UILINE_OK;
}

static uiline_rc leave(uiline *line, uint64_t person, bool reset) {
    uiline_conn *conn = find(line, person);
    if (conn == NULL) return UILINE_ARG;
    conn->left = true;
    conn->reset = reset;
    uiline_settle(conn);
    return UILINE_OK;
}

uiline_rc uiline_close(uiline *line, uint64_t person) {
    return leave(line, person, false);
}

uiline_rc uiline_reset(uiline *line, uint64_t person) {
    return leave(line, person, true);
}

uint32_t uiline_open(const uiline *line) {
    uint32_t count = 0;
    if (line == NULL) return 0;
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        if (line->conns[index].person != 0) count++;
    }
    return count;
}

bool uiline_facts_of(const uiline *line, uint64_t person, uiline_facts *facts) {
    uint32_t place = place_of(line, person);
    const uiline_conn *conn;
    if (place == UILINE_CONNS || facts == NULL) return false;
    conn = &line->conns[place];
    *facts = (uiline_facts){.unread_by_program = conn->said.len, .unread_by_person = conn->told.len,
                            .accepted = conn->accepted, .ended = conn->ended, .stopped = conn->stopped};
    return true;
}

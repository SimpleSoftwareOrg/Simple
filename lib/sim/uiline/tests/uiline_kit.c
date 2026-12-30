#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "lib/sim/uiline/tests/uiline_kit.h"

uiline uilinekit_line;
simclock_t uilinekit_clock;
uilinekit_server uilinekit_program;
const char uilinekit_path[] = "/run/sim/line.sock";

punix_rc_t uilinekit_listen(uilinekit_server *server) {
    punix_slots_t slots = {server->handles, server->wait_handles, UILINEKIT_CONNS};
    if (!punix_init(&server->listener, uiline_table(), &uilinekit_line, slots)) return PUNIX_ARG;
    return punix_listen(&server->listener, uilinekit_path, 0600);
}

bool uilinekit_open(uint64_t seed) {
    simclock_init(&uilinekit_clock, UILINEKIT_START_MS);
    if (!uiline_init(&uilinekit_line, &uilinekit_clock, seed)) return false;
    return uilinekit_listen(&uilinekit_program) == PUNIX_OK;
}

uint64_t uilinekit_come(uint32_t *conn) {
    uint64_t person = 0;
    if (uiline_connect(&uilinekit_line, uilinekit_path, &person) != UILINE_OK) return 0;
    return punix_accept(&uilinekit_program.listener, conn) == PUNIX_OK ? person : 0;
}

uiline_rc uilinekit_say(uint64_t person, const char *line) {
    return uiline_write(&uilinekit_line, person, line, testfit_u32(strlen(line)));
}

size_t uilinekit_hear(uint32_t conn, void *bytes, size_t cap) {
    size_t len = 0;
    punix_buf_t room = {bytes, cap};
    return punix_recv(&uilinekit_program.listener, conn, room, &len) == PUNIX_OK ? len : SIZE_MAX;
}

size_t uilinekit_tell(uint32_t conn, const void *bytes, size_t len) {
    size_t put = 0;
    punix_cbuf_t rest = {bytes, len};
    return punix_send(&uilinekit_program.listener, conn, rest, &put) == PUNIX_OK ? put : 0;
}

bool uilinekit_reads(uint64_t person, const char *line) {
    char room[UILINEKIT_LINE];
    uiline_text text = {.bytes = room, .cap = sizeof room};
    if (uiline_take(&uilinekit_line, person, &text) != UILINE_OK) return false;
    return text.len == strlen(line) && memcmp(room, line, text.len) == 0;
}

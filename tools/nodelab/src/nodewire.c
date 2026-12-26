#include "tools/nodelab/nodewire.h"

#include <errno.h>
#include <stdio.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "tools/nodelab/wireloop.h"
#include "tools/nodelab/wiresock.h"

enum { WIRE_FILE = 16384, WIRE_AGAIN_MS = 250, WIRE_WORDS = 5, WIRE_BROKEN = 1, WIRE_REFUSED = 2 };

static wireloop wire;
static wirerules fresh;
static posix_clock_t steady;
static char text[WIRE_FILE];

static int32_t complain(const char *what, int32_t code) {
    (void)fprintf(stderr, "nodewire: %s\n", what);
    return code;
}

static bool read_file(const char *path, core_str_t *found) {
    FILE *stream = fopen(path, "rb");
    bool good;
    *found = (core_str_t){text, 0};
    if (stream == NULL) return errno == ENOENT;
    found->len = fread(text, 1, sizeof text, stream);
    good = ferror(stream) == 0 && found->len < sizeof text;
    (void)fclose(stream);
    return good;
}

static bool reload(const char *path) {
    core_str_t found;
    uint32_t line;
    if (!read_file(path, &found)) {
        (void)complain("the rules cannot be read, or are too long", WIRE_BROKEN);
        return false;
    }
    line = wirerules_read(&fresh, found);
    if (line != 0) {
        (void)fprintf(stderr, "nodewire: line %u of the rules cannot be read\n", line);
        return false;
    }
    wireloop_rules(&wire, &fresh);
    return true;
}

static int32_t run(const char *rules) {
    uint64_t next = 0;
    while (true) {
        uint64_t now = wire.clock.ops->now_ms(wire.clock.ctx);
        if (now >= next) {
            if (!reload(rules)) return WIRE_BROKEN;
            next = now + WIRE_AGAIN_MS;
        }
        if (!wireloop_turn(&wire, (uint32_t)(next - now))) return complain("waiting failed", WIRE_BROKEN);
    }
}

int32_t nodewire_main(int32_t count, char **words) {
    uint64_t port;
    if (count != WIRE_WORDS || !core_parse_u64(core_str_from_cstr(words[2]), &port) || port > UINT16_MAX) {
        return complain("ADDRESS PORT SOCKET RULES", WIRE_REFUSED);
    }
    (void)posix_clock_init_real(&steady);
    wire.path = words[3];
    wire.clock = posix_clock_port(&steady);
    wire.log = stdout;
    wire.listener = wiresock_listen(words[1], (uint16_t)port);
    if (wire.listener < 0) return complain("cannot listen there", WIRE_REFUSED);
    (void)setvbuf(stdout, NULL, _IOLBF, BUFSIZ);
    (void)fprintf(stdout, "listening %u\n", (uint32_t)wiresock_port(wire.listener));
    return run(words[4]);
}

#include <stdio.h>
#include <stdlib.h>

#include "lib/io/ownroom/ownroom.h"
#include "tools/landfit/src/landfit_internal.h"

static ownroom temp_room;

static const char *base_folder(void) {
    const char *named = getenv("TMPDIR");
    return (named != NULL && named[0] == '/') ? named : "/tmp";
}

bool landfit_temp_name(const landfit_git_state *state, char out[GITRUN_PATH_BYTES + 1], const char *tail) {
    if (!temp_room.is_open && !ownroom_open(&temp_room, base_folder(), "landfit-room-")) return false;
    if (!ownroom_stands(&temp_room)) return false;
    int length = snprintf(out, GITRUN_PATH_BYTES + 1u, "%s/%u%s", temp_room.path, state->temp_seq, tail);
    return length > 0 && length <= GITRUN_PATH_BYTES;
}

void landfit_temp_clear(void) {
    (void)ownroom_clear(&temp_room);
}

void landfit_temp_end(void) {
    ownroom_end(&temp_room);
}

#include "lib/drv/rootswap/src/rootswap_internal.h"

void rootswap_watch(rootswap *swap, const root_world *real) {
    swap->world = *real;
    swap->world.heard = &swap->heard;
    swap->world.transport.keeper = swap;
    swap->world.transport.kept = rootswap_signin_kept;
}

void rootswap_say_why(rootswap *swap, const char *sentence, evhost_rc result) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, sentence);
    if (result != EVHOST_OK) root_line_put(&line, root_host_rc_name(result));
    root_line_say(&crew, &line, true);
}

void rootswap_say(rootswap *swap, const char *sentence) {
    rootswap_say_why(swap, sentence, EVHOST_OK);
}

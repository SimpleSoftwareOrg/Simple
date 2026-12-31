#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_own/posix_own.h"

void rootswap_watch(rootswap *swap, const root_world *real) {
    swap->world = *real;
    swap->world.heard = &swap->heard;
    swap->world.transport.keeper = swap;
    swap->world.transport.kept = rootswap_signin_kept;
}

void rootswap_copy_text(char *into, size_t cap, const char *text) {
    size_t length = 0;
    while (length + 1u < cap && text[length] != '\0') {
        into[length] = text[length];
        length++;
    }
    into[length] = '\0';
}

static void say_parts(rootswap *swap, const char *prefix, const char *sentence, evhost_rc result) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    if (prefix != NULL) root_line_put(&line, prefix);
    root_line_put(&line, sentence);
    if (result != EVHOST_OK) root_line_put(&line, root_host_rc_name(result));
    root_line_say(&crew, &line, true);
}

void rootswap_say_why(rootswap *swap, const char *sentence, evhost_rc result) {
    say_parts(swap, NULL, sentence, result);
}

void rootswap_say_waits(rootswap *swap, const char *sentence, evhost_rc result) {
    say_parts(swap, "the next application waits for a start: ", sentence, result);
}

void rootswap_note(rootswap *swap, const char *sentence) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, sentence);
    root_line_say(&crew, &line, false);
}

void rootswap_say(rootswap *swap, const char *sentence) {
    rootswap_say_why(swap, sentence, EVHOST_OK);
}

void rootswap_part_ways(rootswap *swap) {
    const size_t used = pown_wipe();
    const bool was_deep = swap->stack_used > POWN_STACK_MOST;
    swap->owes_wipe = false;
    if (used > swap->stack_used) swap->stack_used = used;
    if (used > POWN_STACK_MOST && !was_deep) rootswap_say(swap, "the stack was used deeper than it is emptied between two applications");
}

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"
#include "systems/factory_work/run/run_tools/run_tools_text.h"

static void run_screen_stars(core_str_t line, core_str_t piece, char *into) {
    size_t from = (size_t)(piece.ptr - line.ptr);
    size_t end = from + piece.len;
    size_t place = 0;
    while (place < end) {
        bool hide = false;
        size_t next = place + run_tools_step(line, place, &hide);
        size_t first = place > from ? place : from;
        size_t last = next < end ? next : end;
        if (hide && last > first) memset(into + first - from, '*', last - first);
        place = next;
    }
}

static void run_screen_piece(json_writer_t *writer, core_str_t line, core_str_t piece) {
    char starred[RUN_SCREEN_PIECE_MAX] = {0};
    if (piece.len > 0u) memcpy(starred, piece.ptr, piece.len);
    run_screen_stars(line, piece, starred);
    json_w_string(writer, (core_str_t){starred, piece.len});
}

void run_screen_pieces(json_writer_t *writer, core_str_t line) {
    core_str_t rest = line;
    while (rest.len > RUN_SCREEN_PIECE_MAX) {
        size_t cut = RUN_SCREEN_PIECE_MAX;
        while (cut > 1u && run_screen_inside(rest, cut)) cut--;
        run_screen_piece(writer, line, (core_str_t){rest.ptr, cut});
        rest = (core_str_t){rest.ptr + cut, rest.len - cut};
    }
    run_screen_piece(writer, line, rest);
}

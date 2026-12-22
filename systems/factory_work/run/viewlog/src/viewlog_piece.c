#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/viewlog/src/viewlog_piece.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { VIEWLOG_LEAD_MASK = 0xC0, VIEWLOG_LEAD_INSIDE = 0x80 };

bool viewlog_inside(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    return place > 0u && (bytes[place] & VIEWLOG_LEAD_MASK) == VIEWLOG_LEAD_INSIDE;
}

static void viewlog_stars(core_str_t line, core_str_t piece, char *into) {
    size_t from = (size_t)(piece.ptr - line.ptr);
    size_t end = from + piece.len;
    size_t place = 0;
    while (place < end) {
        bool hide = false;
        size_t next = place + hide_step(line, place, &hide);
        size_t first = place > from ? place : from;
        size_t last = next < end ? next : end;
        if (hide && last > first) memset(into + first - from, '*', last - first);
        place = next;
    }
}

static void viewlog_piece(json_writer_t *writer, core_str_t line, core_str_t piece) {
    char starred[VIEWLOG_PIECE_MAX] = {0};
    if (piece.len > 0u) memcpy(starred, piece.ptr, piece.len);
    viewlog_stars(line, piece, starred);
    json_w_string(writer, (core_str_t){starred, piece.len});
}

void viewlog_pieces(json_writer_t *writer, core_str_t line) {
    core_str_t rest = line;
    while (rest.len > VIEWLOG_PIECE_MAX) {
        size_t cut = VIEWLOG_PIECE_MAX;
        while (cut > 1u && viewlog_inside(rest, cut)) cut--;
        viewlog_piece(writer, line, (core_str_t){rest.ptr, cut});
        rest = (core_str_t){rest.ptr + cut, rest.len - cut};
    }
    viewlog_piece(writer, line, rest);
}

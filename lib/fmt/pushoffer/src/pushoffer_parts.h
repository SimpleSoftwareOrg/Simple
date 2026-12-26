#ifndef LIB_FMT_PUSHOFFER_SRC_PUSHOFFER_PARTS_H
#define LIB_FMT_PUSHOFFER_SRC_PUSHOFFER_PARTS_H

#include "lib/fmt/pushoffer/pushoffer.h"

void pushoffer_break(pushoffer_reader *reader, pushoffer_fault fault);
void pushoffer_end_packet(pushoffer_reader *reader);
void pushoffer_end_section(pushoffer_reader *reader);

#endif

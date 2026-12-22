#ifndef SYSTEMS_FACTORY_WORK_RUN_VIEWLOG_SRC_VIEWLOG_PIECE_H
#define SYSTEMS_FACTORY_WORK_RUN_VIEWLOG_SRC_VIEWLOG_PIECE_H

#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"

void viewlog_pieces(json_writer_t *writer, core_str_t line);

#endif

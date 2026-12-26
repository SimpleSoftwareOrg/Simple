#ifndef TOOLS_MEASURE_FILE_SRC_MEASUREFILE_PARTS_H
#define TOOLS_MEASURE_FILE_SRC_MEASUREFILE_PARTS_H

#include "tools/measure/file/measurefile.h"

enum { MEASUREFILE_HOUR_MS = 3600000 };

bool measurefile_look(ports_kfs_t folder, measurefile_folder *seen);
void measurefile_tidy(measurefile *file);

bool measurefile_is_sound(const measurefile *file, const ev_head *head, const unsigned char *payload);
void measurefile_remember(measurefile *file, const ev_head *head, const unsigned char *payload);
void measurefile_begin_group(measurefile *file);
void measurefile_put(measurefile *file, uint16_t system, const ev_head *head, const void *payload);
void measurefile_put_closed(measurefile *file);

#endif

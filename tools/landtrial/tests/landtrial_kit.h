#ifndef TOOLS_LANDTRIAL_TESTS_LANDTRIAL_KIT_H
#define TOOLS_LANDTRIAL_TESTS_LANDTRIAL_KIT_H

#include "tools/landtrial/landtrial.h"

extern landtrial_room landtrial_kit_room;
extern char landtrial_kit_text[LANDTRIAL_TEXT];

landtrial_case landtrial_kit_calm(void);
landtrial_request landtrial_kit_request(const landtrial_case *cases, uint32_t case_count);
bool landtrial_kit_write(const landtrial_request *request);
const char *landtrial_kit_last_line(void);

#endif

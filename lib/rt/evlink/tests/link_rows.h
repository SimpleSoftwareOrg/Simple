#ifndef LIB_RT_EVLINK_TESTS_LINK_ROWS_H
#define LIB_RT_EVLINK_TESTS_LINK_ROWS_H

#include <stdbool.h>
#include <stdint.h>

uint32_t link_rows_before(unsigned char *body, uint32_t size);
bool link_rows_file_before(unsigned char *file, uint32_t size);

#endif

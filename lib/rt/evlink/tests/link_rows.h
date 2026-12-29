#ifndef LIB_RT_EVLINK_TESTS_LINK_ROWS_H
#define LIB_RT_EVLINK_TESTS_LINK_ROWS_H

#include <stdbool.h>
#include <stdint.h>

__attribute__((warn_unused_result)) uint32_t link_rows_before(unsigned char *body, uint32_t size);
__attribute__((warn_unused_result)) bool link_rows_file_before(unsigned char *file, uint32_t size);

#endif

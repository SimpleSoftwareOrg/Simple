#include "lib/io/posix_dl/tests/part.h"

static int32_t part_join(int32_t left, int32_t right) { return left * right; }

const part_table part_shown = {.numbers = {PART_CONTRACT, sizeof(part_table)}, .join = part_join};

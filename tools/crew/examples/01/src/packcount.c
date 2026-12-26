#include "tools/crew/examples/01/packcount.h"

bool packcount(uint64_t things, uint64_t each, uint64_t *packs) {
    if (each == 0) return false;
    *packs = things / each + (things % each != 0 ? 1u : 0u);
    return true;
}

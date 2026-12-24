#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_names/run_names.h"

enum { RUN_NAMES_BASE = 10 };

const char run_names_docker[] = "docker";
const char run_names_docker_second[] = "docker-2";
const char run_names_docker_kill[] = "docker-kill";
const char run_names_work_dir[] = "runs";

static const char run_names_digits[] = "0123456789";

size_t run_names_decimal(uint64_t value, char *out) {
    char reversed[RUN_NAMES_DIGITS_MAX];
    uint64_t rest = value;
    size_t count = 0;
    do {
        reversed[count] = run_names_digits[rest % RUN_NAMES_BASE];
        rest /= RUN_NAMES_BASE;
        count++;
    } while (rest != 0u);
    for (size_t index = 0; index < count; index++) {
        out[index] = reversed[count - 1u - index];
    }
    return count;
}

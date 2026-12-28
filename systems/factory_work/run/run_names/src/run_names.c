#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_names/run_names.h"

enum { RUN_NAMES_BASE = 10 };

const char run_names_docker[] = "docker";
const char run_names_docker_kill[] = "docker-kill";
const char run_names_work_dir[] = "runs";

static const char run_names_digits[] = "0123456789";

static const char *const run_names_places[] = {run_names_docker, run_names_docker, "docker-2", "docker-3", "docker-4"};

const char *run_names_docker_of(uint8_t place) {
    return place < sizeof run_names_places / sizeof run_names_places[0] ? run_names_places[place] : run_names_docker;
}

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

#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"

int main(int count, char **words) {
    if (!factory_drivers_ready()) return ROOT_EXIT_FAILED;
    return root_main(&factory_root_config, count, words);
}

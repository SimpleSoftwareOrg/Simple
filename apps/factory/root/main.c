#include "apps/factory/root/factory_root.h"

int main(int count, char **words) {
    return root_main(&factory_root_config, count, words);
}

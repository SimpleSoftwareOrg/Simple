#include "apps/demo/root/demo_root.h"
#include "rt/platform.h"

int main(int count, char **words) {
    return root_main(&demo_root_config, count, words);
}

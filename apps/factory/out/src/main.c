#include "apps/factory/out/factory_out.h"

extern char **environ;

int main(int argc, char **argv) {
    return fout_main(argc, argv, environ);
}

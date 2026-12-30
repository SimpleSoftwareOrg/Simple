#include "apps/factory/starter/starter.h"

extern char **environ;

static starter program;

int main(int count, char **words) {
    return starter_main(&program, count, words, environ);
}

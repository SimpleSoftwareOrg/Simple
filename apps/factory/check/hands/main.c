#include "apps/factory/check/hands/hands_io.h"

static hands_work hands_state;

int main(int count, char **words) {
    return hands_main(&hands_state, count, words);
}

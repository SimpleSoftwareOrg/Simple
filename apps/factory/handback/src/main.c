#include "apps/factory/handback/handback.h"

int main(int count, char **words) {
    return handback_main(&handback_today, count, words);
}

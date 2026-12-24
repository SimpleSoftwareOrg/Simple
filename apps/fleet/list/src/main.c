#include <stdio.h>

#include "apps/fleet/list/fleetlist.h"

int main(int count, char **words) {
    return fleetlist_main(count, words, stdout, stderr);
}

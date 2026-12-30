#include "apps/factory/app/factory_app.h"
#include "apps/factory/check/check.h"

static check_work work;

int main(int count, char **words) {
    return check_main(&work, &factory_host, count, words);
}

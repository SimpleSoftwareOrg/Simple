#include "apps/factory/relay/factory_relay.h"

int main(int count, char **arguments) {
    return (int)factory_relay_start((int32_t)count, arguments);
}

#include <string.h>

#include "lib/sim/hostsim/hostsim_unix.h"

static void end_client(hostsim_unix_client *cli, uint64_t now) {
    if (cli->accepted && !cli->closed) {
        cli->closed = true;
        cli->closes++;
        cli->closed_ms = now;
        return;
    }
    if (!cli->accepted && !cli->refused && cli->arrive_ms <= now) cli->refused = true;
}

void hostsim_unix_crash(hostsim_unix *sim) {
    uint64_t now;
    if (sim == NULL) return;
    now = hostsim_unix_now(sim);
    if (sim->bound && !sim->live_elsewhere && !sim->not_socket) sim->stale_socket = true;
    sim->listening = false;
    sim->listener_handle = -1;
    for (uint32_t index = 0; index < sim->client_count; index++) end_client(&sim->clients[index], now);
}

uint32_t hostsim_unix_client_drain(hostsim_unix *sim, uint32_t client, uint32_t most) {
    hostsim_unix_client *cli;
    uint32_t take;
    if (sim == NULL || client == 0u || client > sim->client_count) return 0u;
    cli = &sim->clients[client - 1u];
    take = most < cli->answer_len ? most : cli->answer_len;
    memmove(cli->answer, cli->answer + take, cli->answer_len - take);
    cli->answer_len -= take;
    cli->drained += take;
    return take;
}

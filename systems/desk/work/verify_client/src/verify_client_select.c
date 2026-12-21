#include "systems/desk/work/verify_client/verify_client.h"

uint32_t verify_client_local_asked(const verify_client_state *state) {
    return state == NULL ? 0u : state->run.local_asked;
}

uint32_t verify_client_local_matched(const verify_client_state *state) {
    return state == NULL ? 0u : state->run.local_matched;
}

uint32_t verify_client_local_model(const verify_client_state *state) {
    return state == NULL ? 0u : state->run.local_model;
}

uint32_t verify_client_local_no(const verify_client_state *state) {
    return state == NULL ? 0u : state->run.local_no;
}

uint32_t verify_client_local_run_id(const verify_client_state *state) {
    return state == NULL || state->run.valid == 0u ? 0u : state->run.run_id;
}

#ifndef LIB_SIM_ACCOUNTSIM_SRC_ACCOUNTSIM_WINDOW_H
#define LIB_SIM_ACCOUNTSIM_SRC_ACCOUNTSIM_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/accountsim/accountsim.h"

__attribute__((warn_unused_result)) static inline uint64_t accountsim_plus(uint64_t left, uint64_t right) {
    return left <= UINT64_MAX - right ? left + right : UINT64_MAX;
}

__attribute__((warn_unused_result)) bool accountsim_window_holds(const accountsim_window *window);
__attribute__((warn_unused_result)) uint64_t accountsim_full_until(const accountsim *sim, uint32_t account, uint32_t model);
void accountsim_charge(accountsim *sim, const accountsim_session *session, const uint64_t *tokens);

#endif

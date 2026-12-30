#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stddef.h>

#include "lib/io/posix_signal/posix_signal.h"

bool posix_signal_catch(int32_t signal_number, void (*handler)(int32_t signal_number)) {
    struct sigaction action = {.sa_handler = handler};
    sigset_t one;
    if (sigemptyset(&action.sa_mask) != 0 || sigemptyset(&one) != 0 || sigaddset(&one, signal_number) != 0) return false;
    return sigaction(signal_number, &action, NULL) == 0 && sigprocmask(SIG_UNBLOCK, &one, NULL) == 0;
}

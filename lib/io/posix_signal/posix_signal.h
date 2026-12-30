#ifndef LIB_IO_POSIX_SIGNAL_POSIX_SIGNAL_H
#define LIB_IO_POSIX_SIGNAL_POSIX_SIGNAL_H

#include <stdbool.h>
#include <stdint.h>

/* Every signal of this number calls `handler` from now on, not only the first. A system call that waits returns EINTR
 * (no SA_RESTART). False when the system refuses the number. */
__attribute__((warn_unused_result)) bool posix_signal_catch(int32_t signal_number, void (*handler)(int32_t signal_number));

#endif

#ifndef LIB_IO_POSIX_SIGNAL_POSIX_SIGNAL_H
#define LIB_IO_POSIX_SIGNAL_POSIX_SIGNAL_H

#include <stdbool.h>

/* Every signal of this number calls `handler` from now on, not only the first. A system call that waits returns EINTR
 * (no SA_RESTART). False when the system refuses the number. */
bool posix_signal_catch(int signal_number, void (*handler)(int signal_number));

#endif

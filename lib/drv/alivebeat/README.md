# alivebeat: the main program tells the service manager that it still works

A program that hangs looks alive from outside. This driver sends the service manager a sign of life only when real work was
possible, and is silent otherwise. A watchdog of our own is not needed: systemd ends and starts a silent program.

| Call | When |
|---|---|
| `alivebeat_init` | once at the start. `place` is the value of `NOTIFY_SOCKET`, `watchdog_us` that of `WATCHDOG_USEC`; the caller reads both. The text of `place` must live as long as the `alivebeat` |
| `alivebeat_ready` | once, when the replay of the start is done |
| `alivebeat_turn_done` | the loop finished a turn |
| `alivebeat_appended` | after each append to the event file that was tried, with its result |
| `alivebeat_send` | once in each turn, with a monotonic clock in milliseconds. Only this call sends `READY=1` and `WATCHDOG=1` |
| `alivebeat_stopping` | at an ordered end. Sends `STOPPING=1` at once, one attempt; nothing is sent after it |

- `WATCHDOG=1` goes at half of the asked time, and only when a turn was finished since the last text **and** the last append did
  not fail. So a loop that hangs and a file that cannot be written both end the beat.
- Without `NOTIFY_SOCKET` nothing is sent. Without `WATCHDOG_USEC`, or with a value that is no number, there is no beat, but
  `READY=1` and `STOPPING=1` still go: a unit of the kind `notify` waits for `READY=1`.
- The place begins with `/` or `@` and has 2 to 107 bytes. `WATCHDOG_PID` is not looked at: the caller does not hand the two
  names on to its children.
- The port `send` never waits. A `READY=1` or `WATCHDOG=1` that was not taken is tried again with the next `alivebeat_send`.
  `alivebeat_datagram` is the real port: one datagram of 1 to 32 bytes on a socket of its own, closed at once.
- **Ask for at least 10 s.** The loop of `lib/drv/loop` may wait 1 s in a turn, and a beat can only go between two turns.
- Low space alone (`DRVLOOP_LOW_SPACE`) is no failed append and does not end the beat: the loop goes on by itself when there is
  space again, and a restart makes none.

## Lines of a unit file

```
[Unit]
StartLimitIntervalSec=10min
StartLimitBurst=3

[Service]
Type=notify
TimeoutStartSec=2min
TimeoutStopSec=30s
WatchdogSec=30s
Restart=on-failure
RestartSec=2s
```

At most 3 starts in 10 minutes, then it stays down until a person starts it. `TimeoutStartSec` must be longer than the longest
replay, because `READY=1` comes after it. **Three whole tries must fit into the 10 minutes**, else the limit is never reached and
it starts for ever: here 3 times (2 min to start + 30 s of silence + 30 s to stop + 2 s) is 9 min 6 s. Who raises one time raises
`StartLimitIntervalSec` too. These lines were not tried with a program that hangs.

Not here: a unit of a real machine, watching other programs, the link into an application.

## Tests

`alivebeat_test` has a made-up port and clock and holds each limit at its last and its first millisecond.
`alivebeat_real_test` uses real sockets: the three texts, a name with `@`, the longest place and the longest text, nobody
listening, a socket that is full.
`alivebeat_fuzz` makes any order of calls and compares each attempt with its own simple record of what is owed.

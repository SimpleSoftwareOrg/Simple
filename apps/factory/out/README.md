# apps/factory/out

The one way out for an agent: agy (`FACTORY_ENGINE=agy`, #302), OpenCode (`FACTORY_ENGINE=opencode`) and Claude Code (#1112). Its container has no network. `factory-out` runs
HAProxy on the host and opens a Unix socket in a folder; the container gets that folder read-only, with a second HAProxy that carries port 443 of
its loopback address to the socket. `hosts` in the same folder sends the listed names there.

```sh
apps/factory/out/factory-out --dir DIR --haproxy TREE [--program agy|claude|opencode] [--requests PER_HOUR] [--login FILE]   # stays in the foreground
apps/factory/out/tests/out_test.sh TREE                                       # in a container without network; ends with "out_test: ok"
```

`FACTORY_AGY_OUT_DIR` is the folder above up to four such folders: `FACTORY_AGY_OUT_DIR/1` to `FACTORY_AGY_OUT_DIR/4` are each the `DIR` of one `factory-out`, and a run sees only the `box` of its place. `FACTORY_OPENCODE_OUT_DIR` is such a folder for OpenCode. `DIR/private` holds the certificate's key and is never mounted. `TREE` is an unpacked HAProxy (tried with
3.2.25) with `usr/sbin/haproxy`, the libraries it needs and its loader in `lib`.

## What passes

`allowed.txt` is the whole list: program, method, name, path. One `factory-out` opens the lines of one program, agy's when `--program` is not said.
Claude Code has one line, the request to the model: its reports, files, sessions, batches and the question for its limits stay closed. OpenCode has one
line too, the chat of the OpenCode Go plan: the models of the other form (`responses`), the plan's list of models, the account and shared sessions stay closed. The first name
of a program is also the one that answers our own question. A request passes when the greeting (SNI) and the inner `Host` are the same listed name, and
method and path are on the list. It then goes to that name, with that `Host`, over a connection whose certificate must be for that name.
That connection speaks HTTP/1.1. Over HTTP/2 the real servers ended every request from HAProxy, and the client got 502 (measured on all three names; the
reason is not known). The test's server offers HTTP/2 first, as they do, and must be asked in HTTP/1.1.
Everything else gets 403 and is not sent on. The names alone would not do: the model's server also offers uploads, a web fetcher, remote commands and
the recording of whole conversations, and other services share the certificate of the sign-in server.

HAProxy ends the encryption, with a certificate of its own that only this container trusts; its authority's key is thrown away when it is made. The
certificate is made again when it has under 30 days left or the names change. A container that is running then does not know the new one.

- **Two lengths, two names, a length with a sign, a folded name, a space before the colon:** 400.
- **A folded header line, bare line feeds:** HAProxy repairs them while it reads. The test holds that exactly one clean
  request arrives, and that a request hidden behind the first one does not.
- **A body in chunks:** 411. It states no length, and a large body is how a whole repository would leave. agy's model calls do state
  their length (the first real task: 19 of 19).
- **A POST that states no length, HTTP/2 inside the connection:** 411 and 400. In HTTP/2 a body needs neither a length nor chunks.
- **A stated length over 16 MiB:** 413.
- **Another protocol asked for (`Upgrade`):** 400. A server that changes it unasked (101): 502. After a change HAProxy would read nothing more.
- **More than PER_HOUR requests in an hour (1,000 if not said):** 429, in the log. The count belongs to one `factory-out`, not to a run: with more
  runs, each has its own `factory-out`, its own socket and its own count, so one run cannot use up the other's. Refused requests count too: after a run
  that floods, the next start in that place is told so for up to an hour: our own question gets 429 instead of 403, and
  `factory-agent` ends with 75 before it copies the login. The count is in memory, so a restart of the way out begins the hour anew.
- **A connection that says nothing:** closed after 20 seconds. **A body that stops coming:** answered with 400 after 30
  seconds, when the connection to the server ends too; the client's own connection is closed after 60. Measured, through both HAProxies.
- **A server that is silent:** it may take 15 minutes for its answer. The test holds 60 seconds.
- **A list that is empty or has a wrong line:** no start.
- **The real server is away, or shows another name's certificate:** 503. **`factory-out` is not running:** the connection closes at once.

`refused 403 own-check` in the log is our own question: the launcher asks it at the start of the factory, and `factory-agent` before every start of
agy, and after an agy that failed, to see that the way out answers. It is `GET https://oauth2.googleapis.com/own-check`, for Claude Code `GET https://api.anthropic.com/own-check`, for OpenCode `GET https://opencode.ai/own-check`, and goes nowhere. It answers 403, or 429 when this hour's requests
are used up; it is not counted itself, and 200 of them an hour are logged. More of them than starts are not ours: an
agent can ask it too.

Its answer carries `x-factory-signin: ASKED WAITING REFUSED`, three counts since the way out started of `POST .../token`: the ones passed
on; those passed on since the last one that got an answer other than 502, 503 or 504; and the ones answered 400, 401 or 403. Numbers only. HAProxy runs with one thread (`nbthread 1`), so no two answers add to a count at once; the test sends 200 sign-ins together and
finds 200 asked and none waiting. `factory-agent` compares them
to tell a refused login from a server that gave no answer. They belong to one `factory-out`, as the hourly count does, so a run
sees only the sign-ins of its own place.

`DIR/private/requests.log` is the list of requests, and the only record of what left a container. It goes on over restarts, a hard kill included.
HAProxy writes it through `cat`: given the file itself, HAProxy switches off that lines are added at its end, and a restart then writes over the
beginning. HAProxy runs with one thread: with several, a line is dropped without a word when two of them write at once (measured: about 25 of 20,000).

A start moves a log of over 32 MiB aside to `requests.log.old` and replaces the one that was there; nothing else trims it. Between two starts it grows
by at most PER_HOUR passed requests, PER_HOUR + 200 refused ones, 200 of our own questions and 36,000 broken connections in an hour, about 4.5 MB, and by far less in use. The
limits are there because an agent that asked without pause wrote 3.4 MB in a second, which fills a disk:

- **What the log promises:** a line for every request that passed, as long as its writer keeps up. HAProxy never waits for its log: when the writer
  hangs, it answers and drops the line. Between the two lies a pipe of 64 KiB, about 1,200 lines of a refused request
  or 600 of one that passed. At most PER_HOUR requests pass in an hour and PER_HOUR + 200 are logged. So with 1,000 a writer that is only slow loses
  nothing, and one that hangs for most of an hour can.
- **When lines are lost, it says so:** `factory-out` reads HAProxy's own count (`DroppedLogs`) every 10 seconds, from a socket in `DIR/private` that the container
  does not see. A count that has grown gives one line `LOST N lines of this log since the start` in the log (with the time it was noticed in front) and in its own output; `LOST unknown` means that
  HAProxy did not answer the question. What is lost in the last 10 seconds before the way out ends is not reported.
- **When the log cannot be written** (a full disk, or `cat` is ended), the way out ends too, and whatever started it starts it again. What remains: the request
  whose line did not fit may have passed.
- **Refused requests** are logged until PER_HOUR + 200 requests were asked in the last hour. This limit never leaves out a request that
  passed.
- **New connections:** 600 in a minute, over all runs. The next ones are closed without a line until the minute is quieter; a start in that time can end with
  "its way out does not answer".

The log line is time, verdict, status, method, name, path and bytes. The time is the second (since 1970) in which the connection came in,
not the one in which the line was written: a request is logged when it ends, so a slow one can stand behind a younger one. Every request of a connection has the same time. Lines written before the times
were added have none, and can stand in the same file. A query, a header or a body is never in it. The agent chooses method, name and path,
so they are printed only when they are on the list. Otherwise the line says `not listed` and a sum, which tells whether it was a name one already
has in mind: `printf 'POST NAME PATH' | sha256sum | head -c 16`, in capitals. `refused unread` is a connection that ended before a request could
be read, with the sum of its greeting (`-`: none) and the reason; `no-valid-request` is one that HAProxy could not read.

## The login stays outside: --login FILE

For Claude Code and OpenCode; `--program opencode` does not start without it. FILE holds the one line of `claude setup-token`, or the model key, bare or as
`OPENCODE_API_KEY=KEY`, and can be read by its owner alone; otherwise there is no start. For OpenCode `box/model.key` holds the stand-in. For Claude Code `box/claude-token`
then holds a stand-in of the same form, the same text in every box, to be mounted at `/run/factory/claude-token`. HAProxy takes every `Authorization` and `x-api-key` header
off a listed request and puts the real login in. So neither the agent nor a program that it builds can read the login; what they can still do is ask the
listed path, as far as the hour's count goes. The login is in the environment of the HAProxy process, never in its arguments, its configuration, the log or a
file, and that process writes no core file. A new login counts from the next start of the way out. Without `--login` nothing changes, and the stand-in is taken away.

agy renews its login by itself and keeps it in a file of several tokens, so it still needs a copy inside.

## What it does not do

It does not look into what is sent to a listed path. An agent without `--login` holds a copy of its login; either way it can use the listed methods itself. This is protection
against accidents and simple attempts, not a wall against an agent that wants to tell the model's provider something.

# tools/desk/filter: the desk's way out

One container with Squid for each site. The guest has no network; each of its connections becomes one `socat` of QEMU's to a Unix socket, and behind that
socket stands Squid with the list of hosts of that one site. Nothing listens on the host.

## Use

```sh
./filter.sh build                    # the image from versions.txt, judged by test.sh; only a good one is taken into use
./filter.sh start SITE HOSTS_FILE    # SITE: a to z, digits, -. Starts it, or starts it anew with this list
./filter.sh log SITE
./filter.sh stop SITE
./filter.sh pin && ./filter.sh build # weekly: the newest base image and packages, then the start of every site again
```

`../start.sh --filter $DESK_HOME/filter/SITE` starts a desk that goes out there. It takes the list of hosts from the filter, so there is only one list.
The container starts again by itself after a restart of the machine. A new list ends the open connections of that site.

## What it lets through

Only `CONNECT` to port 443 of a host on the list, over IPv4, to a public address, and only when the greeting inside (TLS) names a host on the list.
Squid reads the greeting, which is not encrypted, and passes the connection on. It never opens TLS, and no guest trusts a certificate of ours.

| Refused | Reason in the log |
|---|---|
| a host that is not on the list; its name is not even looked up | `not-listed` |
| `name` itself, when the list has `*.name` and no other line that covers it | `bare-name` |
| an address in the place of a name | `address-as-name` |
| another port | `port` |
| anything but `CONNECT` | `not-connect` |
| a name with a private, local or reserved address, also beside a public one | `closed-address` |
| a greeting for a host that is not on the list | `greeting` |
| a name with IPv6 addresses only | none; the line has the code 503 |
| something else than TLS | none; the line has `peek` or `splice` and no name in the greeting |

A refused connection is closed without a word. Capitals and a dot at the end of a name change nothing: it is the same host.
A connection on which nothing comes ends after about 10 s, a quiet one after 5 minutes.

The log has a line for each step: one for a connection that is refused at `CONNECT`, two for one that gets as far as the greeting. A line: time, host, port, the name in the greeting, what Squid did, code, reason. No path, no contents. A line break or a blank in the name of a greeting stands there as `%0A` or `%20`. Docker keeps the last 15 MB for each site.

**What it does not stop:** another site that is asked for inside the encrypted connection; a greeting for another host of the same list, or without a name; a
listed name that points to the host's own public address.

## The container

It runs as the user who starts it, without capabilities, with a read-only file system, 512 MB of memory, one processor and 256 processes. IPv6 is off.
Squid listens on the container's own loopback, `socat` offers the Unix socket (mode 0600 in a folder of mode 0700). With `DESK_FILTER_GROUP=GROUP`
the members of that group may use the socket and read the list too, for a QEMU that runs as a user of its own; whoever starts the filter must be in the group. Squid needs a certificate to look
into a greeting; it is made at each start and stays in memory.

**Whoever can start containers can do everything on the host.** So the user who runs QEMU must not be that one. See the last section of `../README.md`.

## Files

| File | What it is |
|---|---|
| `versions.txt` | the base image by its SHA-256, and the moment of Ubuntu's archive for all packages (snapshot.ubuntu.com, signatures checked by apt) |
| `Dockerfile`, `run.sh`, `squid.conf` | the image (Squid, `socat`, `openssl`, `bash`, `sed`, `grep` and their libraries, 45 MB), its first program, Squid's rules |
| `test.sh`, `refusals.py` | the table above against a stand-in; then each rule is taken out once, and what it refused must pass |
| `world.sh` | the stand-in for the world: a container without any network that holds public and private addresses itself |

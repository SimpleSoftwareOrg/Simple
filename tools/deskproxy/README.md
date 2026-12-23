# deskproxy

The only way out for the browser of a guest desktop. The guest has no other network. QEMU starts one `deskproxy` for each
connection the browser makes, and the program ends with that connection. It lets a connection through only to the hosts
in one file, and only to public addresses. It uses static memory only.

## Usage

```
deskproxy --hosts FILE --log FILE [--test-host NAME.test.example SOCKET]
```

Every path is absolute. The connection is file descriptor 0, a socket. QEMU's user network starts it like this:

```
-netdev user,id=net,restrict=on,guestfwd=tcp:10.0.2.100:3128-cmd:"/opt/desk/deskproxy --hosts /run/desk/hosts --log /run/desk/proxy.log"
```

The browser in the guest uses `http://10.0.2.100:3128` as its proxy.

At its start the program closes every descriptor it was given except 0, 1 and 2.

The exit status is `0` after a connection, allowed or refused, `2` for a wrong command line and `3` when the descriptors
cannot be closed (this needs Linux 5.9 or later). QEMU connects standard error to the guest too, so the program writes
nothing there but the usage line.

## What it accepts

The program reads one request head of at most 8,192 bytes, within 10 seconds. It accepts only this request:

```
CONNECT host:443 HTTP/1.1
```

Everything else gets `403 Forbidden` and the end of the connection. A connection on which nothing was asked ends without an
answer: Chrome opens some before it needs them, and would show an early `403` as the next page it loads.

After `200` the bytes pass both ways unread. One side
may finish first, and the rest of the other side still arrives. A connection on which no byte moves for 5 minutes ends.
When the browser has finished and the site sends nothing for 30 seconds, it ends too, and at once when the browser's side
is gone altogether.

## Hosts file

One host for each line, 1 to 256 lines, lower case, at most 128 characters for each name:

```
shop.example
*.shop.example
```

- `shop.example` is that name only.
- `*.shop.example` is every name below it, at any depth, and not `shop.example` itself. At least two parts must follow `*.`.

There are no comments and no empty lines. A line that is wrong, an empty file or a file that cannot be read refuses every
connection. The file is read again for each connection, so a change counts from the next connection on. Replace the file
with a rename, because a half-written file refuses.

An address in place of a name is always refused.

## Addresses

The program uses IPv4 only. It looks the name up once, drops every address that is not public, and connects to one of the
addresses it has checked. There is no second lookup. It tries each address for at most 5 seconds and starts no new try after 15 seconds.
The lookup itself takes as long as the system's resolver allows.

Dropped are private, loopback, link-local, shared, multicast, documentation, test and reserved addresses, and every IPv6
address. With public IPv6 each device of a home network has a public address, so an allowed name could lead to one of
them.

## What it cannot protect against

- A guest that somebody has taken over can still carry data out through any allowed site and through lookups of names
  below a `*.` line.
- The program does not look into the encrypted connection. Such a guest can reach other sites that share the servers of
  an allowed host.
- An allowed name can point at the network's own public IPv4 address. Open nothing on port 443 from outside.

Use a `*.` line only for a domain that belongs to the site alone. `*.co.uk` is accepted, and anybody can get a name there.

## Test host

`--test-host form.test.example /run/desk/site` leads this one name to a Unix socket, without a lookup and without a
network. For this name only, plain requests such as `GET http://form.test.example/ HTTP/1.1` are accepted too and are
passed on unchanged. The name must end in `.test.example` and must also be in the hosts file. A socket path has at most
107 bytes.

## Log

One line for each connection, written when the decision is made:

```
2025-01-31T09:30:00Z shop.example 443 allowed
2025-01-31T09:30:02Z other.example 443 refused not-listed
```

| After `refused` | Meaning |
| --- | --- |
| `no-request` | The browser sent nothing: it closed the connection, or 10 seconds passed. No answer is sent |
| `slow-head` | The head had begun but was not complete after 10 seconds |
| `long-head` | The head was longer than 8,192 bytes |
| `bad-request` | Not a request this program reads |
| `bad-name` | Not a clean host name, or an address |
| `bad-hosts-file` | The hosts file is missing, empty or has a wrong line |
| `not-listed` | The host is not in the hosts file |
| `plain-http` | A plain request to a host that is not the test host |
| `port` | A port other than 443 |
| `no-address` | The name could not be looked up |
| `closed-address` | The name has only addresses that are not public |
| `no-answer` | No address answered |

The log never holds a header, a path or content. A name that is not a clean host name is written as `bad-name`, and `- -`
stands for a request without one. Lines of several connections do not mix. Refused lines are
written up to 8 MB and allowed lines up to 10 MB, so many refusals cannot hide what was allowed. A log that is full or
cannot be written does not stop connections, so look at the file when lines are missing. A host name can itself name a
person, as in `name.shop.example`.

## Tests

`b2 test //tools/deskproxy/...` runs simulated sockets for every rule above, and the whole program on a socket pair
against a server on a Unix socket. The request head and the hosts file each have a fuzz target.

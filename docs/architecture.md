# lnn architecture

`lnn` is a thin command-line client. It parses the user's command and, for remote operations, delegates the work to the local **[lnnd](https://github.com/d3xxdev/lnnd)** daemon. The CLI never opens connections to other machines.

```
 User
  │
  ▼
┌────────┐   Unix socket (JSON)   ┌────────┐   TCP / LNNP   ┌──────────────┐
│  lnn   │ ─────────────────────► │  lnnd  │ ─────────────► │ Remote peers │
│ (CLI)  │ ◄───────────────────── │        │                └──────────────┘
└────────┘      JSON response     └────────┘
```

Everything on the right of the socket — peer sessions, authentication, the wire protocol, request persistence, scheduling — is documented in the lnnd repository:

- [Architecture](https://github.com/d3xxdev/lnnd/blob/main/docs/architecture.md)
- [LNNP protocol](https://github.com/d3xxdev/lnnd/blob/main/docs/protocol.md)
- [Trust model](https://github.com/d3xxdev/lnnd/blob/main/docs/trust-model.md)

## Talking to the daemon

The daemon's IPC contract is specified in [lnnd/docs/ipc.md](https://github.com/d3xxdev/lnnd/blob/main/docs/ipc.md). From the client's side, every command that needs the daemon is one short exchange:

1. Connect to the daemon's Unix socket, `/run/lnnd/lnnd.sock` by default. Only root and the `lnn` group may use it. A lnnd run as a user loads `~/.lnn/lnnd.conf` over its environment, so `lnn` first takes the path from `LNND_IPC_SOCKET` in that file, then from the variable of that name.
2. Write **one** JSON request.
3. **Half-close the write side** of the connection (`shutdown(fd, SHUT_WR)`). The daemon reads until EOF, so it will not process the request until it sees this.
4. Read the JSON response until EOF.

`src/ipc/ipc.c` does the exchange and `src/ipc/requests.c` builds each request and reports the answer. The commands map to the daemon's request ops as follows; the fields and response codes are those of lnnd's ipc.md:

| Command | Request |
|---------|---------|
| `lnn [-s] FILE IP[://PATH]` | `send`, `kind` `symlink` with `-s` and `hardlink` without; `src` is FILE made absolute, `dst` is `/PATH`, left out without PATH |
| `lnn --requests[=SCOPE]` | `list` with `scope` `received` (the default), `sent` or `all` |
| `lnn --accept=ID`, `--reject=ID` | `accept` or `reject` with `lcl_req_id` ID |

On a code other than `0`, `lnn` prints the code's name and `err` and exits with status 1. Success on `send` means the peer stored the request, not that it accepted it.

## Code layout

| Path | Contents |
|------|----------|
| `src/ln/ln.c` | coreutils' `ln`, with lnn's options and dispatch; `git log -p` on it shows the changes |
| `src/ln/remote.c` | Peer operands and the `send` request |
| `src/ipc/` | The socket exchange, the request ops and a small JSON writer and parser |
| `lib/` | gnulib and coreutils sources, vendored unmodified ([lib/README.md](../lib/README.md)) |

Headers live under `include/`, one directory per module, and are included as `<module/file.h>`.

## Link flags

The meaning of `-s`, `--local` and `--virtual` is described in [link-semantics.md](link-semantics.md).

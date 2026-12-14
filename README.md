# lnn (LiNk + Networks)

**lnn** extends the Unix `ln` command with network capabilities — create persistent links to files on remote machines as if they were local.

The name doubles as the protocol: **LiNk + Networks** — Unix `ln` (link) plus an extra `n` for *network*. The daemon speaks **LNNP**, the *LiNk + Networks Protocol*.

> Work in progress — link operations are in development.

```bash
lnn -s ./app.log 192.168.1.34://var/log/app.log  # link a file of yours on a peer
lnn --add-peer 192.168.1.34                      # trust a peer
lnn --peers                                      # list known peers
```

## How it works

`lnn` is the command-line client (C). It is GNU coreutils' `ln` with network extensions, so it is a drop-in replacement for `ln`.

For remote operations the CLI does not talk to other machines itself: it sends a request over a local Unix socket to the **[lnnd](https://github.com/d3xxdev/lnnd)** daemon, which handles peer connections, authentication (Ed25519 mutual handshake), the **LNNP** wire protocol and request persistence. The daemon must be running for remote operations to work.

See [docs/architecture.md](docs/architecture.md) for how the CLI talks to the daemon.

## Build

**Requirements:** GCC, Make, x86-64 Linux with glibc

```bash
git clone https://github.com/d3xxdev/lnn.git
cd lnn
make                 # debug build: build/lnn, plus compile_commands.json
make BUILD=release   # -O2
```

The `ln` part builds on gnulib, vendored from coreutils 9.12 with its `configure` output for x86-64 Linux and glibc; [lib/README.md](lib/README.md) says where each file comes from.

## Usage

### Remote links

A remote link offers a file of this machine to a peer, to be linked on the peer's side. The peer is written `IP`, optionally followed by `://PATH`, the path of the link on its machine:

```bash
lnn -s ./report.pdf 192.168.1.34://home/ana/report.pdf  # symlink request, link at /home/ana/report.pdf
lnn -s ./report.pdf 192.168.1.34                        # symlink request, the peer picks the path
lnn ./report.pdf 192.168.1.34://home/ana/report.pdf     # hard link request
```

lnnd does not send hard link requests yet: it closes the connection without an answer, which `lnn` reports.

The request reaches the peer's lnnd, which keeps it until the peer's user accepts or rejects it (see [Incoming requests](#incoming-requests)). `lnn` succeeds once the peer has stored the request.

Only `-s` and `-v` apply to a remote link. An operand counts as a peer only when the part before `://` is an IP address, so a local file named `host://x` is still a local operand. lnnd does not fetch files from peers, so a peer is refused as the file to link.

Remote links will also differ in **locality** (`--local`, `--virtual`), described in [docs/link-semantics.md](docs/link-semantics.md); those options are planned.

### Peer management

```bash
lnn --add-peer 192.168.1.34                      # add peer using default trusted template
lnn --add-peer 192.168.1.34 --max                # add peer with max trust (any path)
lnn --add-peer 192.168.1.34 --template mytempl   # add peer using a custom template
lnn --peer 192.168.1.34 --allow /path/to/dir     # grant extra path to an existing peer
lnn --peer 192.168.1.34 --anti-flooding 4hours;3requests  # set rate limit for a peer
lnn --block 192.168.1.34                         # block a peer
lnn --name raspi 192.168.1.34                    # give a peer a friendly name
lnn --peers                                      # list known peers
lnn --peers 192.168.1.34                         # show peer info, paths, and rate limit
```

```bash
lnn --remove-peer 192.168.1.34                   # strip all paths (revert to unknown template)
lnn --remove-peer 192.168.1.34 --template tmpl   # remove only the paths from that template
lnn --remove-peer 192.168.1.34 /path/to/dir      # remove a single path
```

Trusted peers can create links directly (no request needed) inside the paths their template grants them. The template is a snapshot — modifying the template later does not change already-added peers. The permission model — templates, anti-flood rules, path matching — is specified in the [lnnd trust model](https://github.com/mixx86/docs/trust-model.md).

### Alerts

```bash
lnn --alert        # show unread alerts
lnn --alert all    # show full alert history
```

Alerts are generated when a peer exceeds their request rate limit or attempts a link to an unauthorized path.

### Incoming requests

Requests from peers without direct permissions are persisted by the daemon as soon as they arrive, so they are not lost if it restarts. They stay pending until you resolve them.

```bash
lnn --requests            # list the pending requests peers sent
lnn --requests sent       # list the pending requests this machine sent
lnn --requests all        # both
lnn --accept 42           # accept the request with ID 42
lnn --reject 42           # reject it
```

The ID is the one `--requests` shows. Choosing the link's path on `--accept`, for a request that left it to you, is planned.

### Local (`ln` compatible)

```bash
lnn file.txt link.txt       # hard link
lnn -s file.txt link.txt    # symbolic link
```

## Documentation

| Document | Contents |
|----------|----------|
| [docs/architecture.md](docs/architecture.md)   | CLI role and how it talks to lnnd |
| [docs/link-semantics.md](docs/link-semantics.md) | Symlink vs hard link, virtual vs local |

Daemon-side documentation (protocol, IPC contract, trust model) lives in the [lnnd repository](https://github.com/mixx86/lnnd).

## Status

| Feature                                      | Status      |
|----------------------------------------------|-------------|
| Remote symlinks                              | In progress |
| Remote hard links                            | In progress |
| Incoming requests (`--requests`, `--accept`, `--reject`) | In progress |
| Peer management (`--add-peer`, ...)          | Planned     |
| Alerts (`--alert`)                           | Planned     |
| Sync mode (`--sync`)                         | Planned     |
| Smart links                                  | Planned     |

Daemon-side status is tracked in the [lnnd README](https://github.com/mixx86/lnnd#status).

## License

Copyright (C) 2026 Gabriel Quintáns Souto

Released under the [GPLv3](LICENSE).

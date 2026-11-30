# Vendored code

Everything under `lib/` is copied unmodified from
[GNU coreutils 9.12](https://ftp.gnu.org/gnu/coreutils/coreutils-9.12.tar.xz)
(signature checked against the GNU keyring). `src/ln/ln.c` is coreutils'
`src/ln.c` with lnn's changes on top; `git log -p src/ln/ln.c` shows them.

| Path              | Origin in coreutils |
|-------------------|---------------------|
| `lib/`            | `lib/`: the gnulib modules `ln` links against, with their headers |
| `lib/coreutils/`  | `src/`: `system.h`, `version.{c,h}`, `force-link.{c,h}`, `relpath.{c,h}` |

The files keep their own licenses (GPLv3+ or LGPL), stated in each header.

## Generated files

`configure` writes some of these files, so they describe the machine it ran
on (x86-64 Linux, glibc, GCC):

- `lib/config.h` and `lib/configmake.h`.
- The gnulib replacement headers made from `*.in.h`: `lib/stdio.h`,
  `lib/string.h`, `lib/wchar.h`, `lib/sys/*.h`, and so on. They
  `#include_next` the system header and must only be seen by code that
  includes `<config.h>` first, which is why the Makefile puts `lib/` on the
  include path only for `lib/` and `src/ln/`.
- `lib/coreutils/version.c`.

It was configured with
`./configure --disable-nls --without-selinux --without-openssl`.

## Which files

The set is the archive members of `libcoreutils.a` that `ln` pulls in when
coreutils links it with `-O2` (`-Wl,-Map`), plus the members defining the
out-of-line copies of gnulib's inline functions (`ialloc`, `memeq`,
`same-inode`, `streq`, ...), which `-O0` builds also need. Each member's
headers come from its dependency file (`lib/.deps/*.Po`).

To update, build the new coreutils, redo both steps and replace `lib/`.

#ifndef REMOTE_H
#define REMOTE_H

#include <stdbool.h>

/*
 * An operand names a peer when it is an IP address, alone or followed by
 * ://PATH. A name that only looks similar ("host://x") stays a local file,
 * so ln's own operands keep their meaning.
 */
bool remote_is_peer(const char *operand);

/*
 * Asks lnnd to offer SRC, a file on this machine, to the peer PEER names,
 * as a symlink or a hard link. Returns lnn's exit status.
 */
int remote_send(bool symbolic, const char *src, const char *peer,
                bool verbose);

#endif /* REMOTE_H */

#ifndef IPC_H
#define IPC_H

#include <stddef.h>

/*
 * One exchange with lnnd, as docs/ipc.md in lnnd specifies: connect, write
 * the whole request, half-close, read the response until EOF. Returns the
 * response, NUL-terminated and malloc'd, or NULL after printing why.
 */
char *ipc_exchange(const char *request, size_t len);

#endif /* IPC_H */

#ifndef REQUESTS_H
#define REQUESTS_H

/*
 * The request ops of lnnd's IPC contract (docs/ipc.md in lnnd). Each one
 * is a single exchange; it reports failures on stderr and returns the exit
 * status for lnn.
 */

/* dst may be NULL: the peer then chooses where the link goes. */
int requests_send(const char *kind, const char *ip, const char *src,
                  const char *dst);
/* scope is "received", "sent" or "all". */
int requests_list(const char *scope);
/* op is "accept" or "reject". */
int requests_resolve(const char *op, unsigned long lcl_req_id);

#endif /* REQUESTS_H */

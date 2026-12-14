#include <config.h>

#include <ln/remote.h>

#include <ipc/requests.h>

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <filenamecat.h>
#include <system.h>

static bool is_ip(const char *s, size_t len) {
  char buf[INET6_ADDRSTRLEN];
  unsigned char addr[sizeof(struct in6_addr)];
  if (len == 0 || len >= sizeof(buf))
    return false;
  memcpy(buf, s, len);
  buf[len] = '\0';
  return inet_pton(AF_INET, buf, addr) == 1 ||
         inet_pton(AF_INET6, buf, addr) == 1;
}

bool remote_is_peer(const char *operand) {
  const char *sep = strstr(operand, "://");
  return is_ip(operand, sep ? (size_t)(sep - operand) : strlen(operand));
}

int remote_send(bool symbolic, const char *src, const char *peer,
                bool verbose) {
  struct stat st;
  if (stat(src, &st) != 0) {
    error(0, errno, "failed to access %s", quoteaf(src));
    return EXIT_FAILURE;
  }

  /* lnnd takes a relative src from /, not from where lnn runs. */
  char *abs_src;
  if (src[0] == '/') {
    abs_src = xstrdup(src);
  } else {
    char *cwd = getcwd(NULL, 0);
    if (!cwd) {
      error(0, errno, "cannot get the current directory");
      return EXIT_FAILURE;
    }
    abs_src = file_name_concat(cwd, src, NULL);
    free(cwd);
  }

  const char *sep = strstr(peer, "://");
  size_t ip_len = sep ? (size_t)(sep - peer) : strlen(peer);
  char *ip = ximemdup0(peer, ip_len);

  /* IP://home/x names /home/x, as lnn's README writes it; IP:// alone, or
   * the bare IP, leaves the path to the peer. */
  char *dst = NULL;
  if (sep && sep[3] != '\0')
    dst = sep[3] == '/' ? xstrdup(sep + 3) : file_name_concat("/", sep + 3,
                                                              NULL);

  int status = requests_send(symbolic ? "symlink" : "hardlink", ip, abs_src,
                             dst);
  if (status == EXIT_SUCCESS && verbose)
    printf("%s %c> %s\n", quoteaf_n(0, peer), symbolic ? '-' : '=',
           quoteaf_n(1, abs_src));

  free(dst);
  free(ip);
  free(abs_src);
  return status;
}

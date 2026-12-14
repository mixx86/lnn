#include <ipc/ipc.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

/* lnnd's own default, where it listens when it runs as root. */
#define DEFAULT_SOCKET "/run/lnnd/lnnd.sock"
/* The daemon's own answers are small; this only bounds a broken one. */
#define MAX_RESPONSE (16 << 20)

/*
 * A lnnd run by this user reads ~/.lnn/lnnd.conf over its environment, so
 * the file is what it listens on; the variable only matters when the file
 * does not set it. A lnnd run as root keeps its config in root's home,
 * which lnn cannot read, and listens on the default.
 */
static char *socket_path(void) {
  const char *home = getenv("HOME");
  if (home) {
    char conf[4096];
    snprintf(conf, sizeof(conf), "%s/.lnn/lnnd.conf", home);
    FILE *f = fopen(conf, "r");
    if (f) {
      char *line = NULL;
      size_t cap = 0;
      ssize_t n;
      char *path = NULL;
      while ((n = getline(&line, &cap, f)) > 0) {
        if (line[n - 1] == '\n')
          line[n - 1] = '\0';
        if (strncmp(line, "LNND_IPC_SOCKET=", 16) == 0) {
          free(path);
          path = strdup(line + 16);
        }
      }
      free(line);
      fclose(f);
      if (path)
        return path;
    }
  }
  const char *env = getenv("LNND_IPC_SOCKET");
  return strdup(env && *env ? env : DEFAULT_SOCKET);
}

static int ipc_connect(void) {
  char *path = socket_path();
  if (!path) {
    perror("lnn");
    return -1;
  }

  struct sockaddr_un addr = {.sun_family = AF_UNIX};
  if (strlen(path) >= sizeof(addr.sun_path)) {
    fprintf(stderr, "lnn: socket path too long: %s\n", path);
    free(path);
    return -1;
  }
  strcpy(addr.sun_path, path);

  int soc = socket(AF_UNIX, SOCK_STREAM, 0);
  if (soc < 0) {
    perror("lnn: socket");
    free(path);
    return -1;
  }
  if (connect(soc, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    /* ENOENT: lnnd never created the socket; ECONNREFUSED: it left the
     * socket behind when it stopped. */
    if (errno == ENOENT || errno == ECONNREFUSED)
      fprintf(stderr, "lnn: lnnd is not running (nothing listening on %s)\n",
              path);
    else if (errno == EACCES)
      fprintf(stderr,
              "lnn: permission denied on %s: lnnd only lets root and the "
              "lnn group in\n",
              path);
    else
      fprintf(stderr, "lnn: cannot reach lnnd at %s: %s\n", path,
              strerror(errno));
    close(soc);
    free(path);
    return -1;
  }
  free(path);
  return soc;
}

static int write_full(int soc, const char *buf, size_t len) {
  while (len > 0) {
    ssize_t n = write(soc, buf, len);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    buf += n;
    len -= n;
  }
  return 0;
}

static char *read_all(int soc) {
  size_t len = 0, cap = 1024;
  char *buf = malloc(cap);
  if (!buf)
    return NULL;
  for (;;) {
    if (len + 1 == cap) {
      if (cap >= MAX_RESPONSE) {
        errno = EMSGSIZE;
        free(buf);
        return NULL;
      }
      char *grown = realloc(buf, cap * 2);
      if (!grown) {
        free(buf);
        return NULL;
      }
      buf = grown;
      cap *= 2;
    }
    ssize_t n = read(soc, buf + len, cap - len - 1);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      free(buf);
      return NULL;
    }
    if (n == 0)
      break;
    len += n;
  }
  buf[len] = '\0';
  return buf;
}

char *ipc_exchange(const char *request, size_t len) {
  int soc = ipc_connect();
  if (soc < 0)
    return NULL;

  /* The daemon reads until EOF, so nothing is handled before this. */
  if (write_full(soc, request, len) < 0 || shutdown(soc, SHUT_WR) < 0) {
    perror("lnn: sending to lnnd");
    close(soc);
    return NULL;
  }

  char *response = read_all(soc);
  if (!response)
    perror("lnn: reading from lnnd");
  close(soc);
  return response;
}

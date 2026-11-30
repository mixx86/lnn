#include <ipc/requests.h>

#include <ipc/ipc.h>
#include <ipc/json.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Indexed by the code lnnd answers with; order is the contract's. */
static const char *const code_names[] = {
    "OK",
    "ErrInvalidMessage",
    "ErrMessageTooLarge",
    "ErrInvalidRequest",
    "ErrUnknownOp",
    "ErrUnknownType",
    "ErrPeerUnreachable",
    "ErrNoReply",
    "ErrPeer",
    "ErrInternal",
    "ErrTimeout",
};

static void begin_request(struct json_writer *w, const char *op) {
  json_begin(w);
  json_add_string(w, "type", "request");
  json_add_string(w, "op", op);
}

/*
 * Sends request, frees it and returns the parsed response if lnnd answered
 * OK; otherwise reports why and returns NULL.
 */
static struct json_value *exchange(char *request) {
  if (!request) {
    fprintf(stderr, "lnn: out of memory\n");
    return NULL;
  }
  char *raw = ipc_exchange(request, strlen(request));
  free(request);
  if (!raw)
    return NULL;
  if (*raw == '\0') {
    fprintf(stderr, "lnn: lnnd closed the connection without answering\n");
    free(raw);
    return NULL;
  }

  struct json_value *res = json_parse(raw);
  const struct json_value *code = json_get(res, "code");
  if (!code || code->type != JSON_NUMBER) {
    fprintf(stderr, "lnn: unexpected answer from lnnd: %s\n", raw);
    json_free(res);
    free(raw);
    return NULL;
  }
  free(raw);
  if (code->number == 0)
    return res;

  int n = (int)code->number;
  const struct json_value *err = json_get(res, "err");
  size_t known = sizeof(code_names) / sizeof(code_names[0]);
  fprintf(stderr, "lnn: %s",
          n > 0 && (size_t)n < known ? code_names[n] : "error");
  if (err && err->type == JSON_STRING)
    fprintf(stderr, ": %s", err->string);
  fputc('\n', stderr);
  json_free(res);
  return NULL;
}

int requests_send(const char *kind, const char *ip, const char *src,
                  const char *dst) {
  struct json_writer w;
  begin_request(&w, "send");
  json_add_string(&w, "kind", kind);
  json_add_string(&w, "ip", ip);
  json_add_string(&w, "src", src);
  if (dst)
    json_add_string(&w, "dst", dst);

  struct json_value *res = exchange(json_end(&w));
  int status = res ? EXIT_SUCCESS : EXIT_FAILURE;
  json_free(res);
  return status;
}

int requests_resolve(const char *op, unsigned long lcl_req_id) {
  struct json_writer w;
  begin_request(&w, op);
  json_add_uint(&w, "lcl_req_id", lcl_req_id);

  struct json_value *res = exchange(json_end(&w));
  int status = res ? EXIT_SUCCESS : EXIT_FAILURE;
  json_free(res);
  return status;
}

static const char *field(const struct json_value *req, const char *key) {
  const struct json_value *v = json_get(req, key);
  return v && v->type == JSON_STRING ? v->string : "-";
}

static double number(const struct json_value *req, const char *key) {
  const struct json_value *v = json_get(req, key);
  return v && v->type == JSON_NUMBER ? v->number : 0;
}

int requests_list(const char *scope) {
  struct json_writer w;
  begin_request(&w, "list");
  json_add_string(&w, "scope", scope);

  struct json_value *res = exchange(json_end(&w));
  if (!res)
    return EXIT_FAILURE;

  const struct json_value *list = json_get(res, "requests");
  if (!list || list->type != JSON_ARRAY) {
    fprintf(stderr, "lnn: lnnd answered list without requests\n");
    json_free(res);
    return EXIT_FAILURE;
  }

  if (list->array.len > 0)
    printf("%-6s %-9s %-36s %-8s %-16s %s\n", "ID", "DIRECTION", "PEER",
           "KIND", "QUEUED", "SRC -> DST");
  for (size_t i = 0; i < list->array.len; i++) {
    const struct json_value *req = &list->array.items[i];
    time_t queued = (time_t)number(req, "enqueued_at");
    char when[32];
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", localtime(&queued));
    printf("%-6.0f %-9s %-36s %-8s %-16s %s -> %s\n",
           number(req, "lcl_req_id"), field(req, "direction"),
           field(req, "uuid"), field(req, "kind"), when, field(req, "src"),
           field(req, "dst"));
  }
  json_free(res);
  return EXIT_SUCCESS;
}

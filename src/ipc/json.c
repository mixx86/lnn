#include <ipc/json.h>

#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Bounds recursion on a malformed response instead of the stack. */
#define MAX_DEPTH 64

static void put(struct json_writer *w, const char *s, size_t n) {
  if (w->failed)
    return;
  if (w->len + n + 1 > w->cap) {
    size_t cap = w->cap ? w->cap : 128;
    while (w->len + n + 1 > cap)
      cap *= 2;
    char *grown = realloc(w->data, cap);
    if (!grown) {
      w->failed = true;
      return;
    }
    w->data = grown;
    w->cap = cap;
  }
  memcpy(w->data + w->len, s, n);
  w->len += n;
  w->data[w->len] = '\0';
}

static void put_str(struct json_writer *w, const char *s) {
  put(w, s, strlen(s));
}

static void put_quoted(struct json_writer *w, const char *s) {
  put(w, "\"", 1);
  for (; *s; s++) {
    unsigned char c = *s;
    switch (c) {
    case '"':
      put_str(w, "\\\"");
      break;
    case '\\':
      put_str(w, "\\\\");
      break;
    case '\n':
      put_str(w, "\\n");
      break;
    case '\r':
      put_str(w, "\\r");
      break;
    case '\t':
      put_str(w, "\\t");
      break;
    default:
      if (c < 0x20) {
        char esc[7];
        snprintf(esc, sizeof(esc), "\\u%04x", c);
        put_str(w, esc);
      } else {
        put(w, (const char *)&c, 1);
      }
    }
  }
  put(w, "\"", 1);
}

static void put_key(struct json_writer *w, const char *key) {
  if (w->len > 1)
    put(w, ",", 1);
  put_quoted(w, key);
  put(w, ":", 1);
}

void json_begin(struct json_writer *w) {
  *w = (struct json_writer){0};
  put(w, "{", 1);
}

void json_add_string(struct json_writer *w, const char *key, const char *val) {
  put_key(w, key);
  put_quoted(w, val);
}

void json_add_uint(struct json_writer *w, const char *key, unsigned long val) {
  char num[24];
  snprintf(num, sizeof(num), "%lu", val);
  put_key(w, key);
  put_str(w, num);
}

char *json_end(struct json_writer *w) {
  put(w, "}", 1);
  if (w->failed) {
    free(w->data);
    return NULL;
  }
  return w->data;
}

struct parser {
  const char *p;
  int depth;
};

static bool parse_value(struct parser *ps, struct json_value *out);

static void skip_ws(struct parser *ps) {
  while (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')
    ps->p++;
}

static bool literal(struct parser *ps, const char *word) {
  size_t n = strlen(word);
  if (strncmp(ps->p, word, n) != 0)
    return false;
  ps->p += n;
  return true;
}

static int hex4(const char *s) {
  int v = 0;
  for (int i = 0; i < 4; i++) {
    char c = s[i];
    v <<= 4;
    if (c >= '0' && c <= '9')
      v |= c - '0';
    else if (c >= 'a' && c <= 'f')
      v |= c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
      v |= c - 'A' + 10;
    else
      return -1;
  }
  return v;
}

static size_t put_utf8(char *dst, uint32_t cp) {
  if (cp < 0x80) {
    dst[0] = cp;
    return 1;
  }
  if (cp < 0x800) {
    dst[0] = 0xC0 | (cp >> 6);
    dst[1] = 0x80 | (cp & 0x3F);
    return 2;
  }
  if (cp < 0x10000) {
    dst[0] = 0xE0 | (cp >> 12);
    dst[1] = 0x80 | ((cp >> 6) & 0x3F);
    dst[2] = 0x80 | (cp & 0x3F);
    return 3;
  }
  dst[0] = 0xF0 | (cp >> 18);
  dst[1] = 0x80 | ((cp >> 12) & 0x3F);
  dst[2] = 0x80 | ((cp >> 6) & 0x3F);
  dst[3] = 0x80 | (cp & 0x3F);
  return 4;
}

/* An escape never decodes to more bytes than it takes, so the output
 * fits in a buffer as long as the quoted input. */
static char *parse_string(struct parser *ps) {
  if (*ps->p != '"')
    return NULL;
  const char *start = ++ps->p;
  const char *end = start;
  while (*end && *end != '"') {
    if (*end == '\\' && end[1])
      end++;
    end++;
  }
  if (*end != '"')
    return NULL;

  char *out = malloc(end - start + 1);
  if (!out)
    return NULL;
  size_t n = 0;
  const char *s = start;
  while (s < end) {
    unsigned char c = *s++;
    if (c < 0x20)
      goto fail;
    if (c != '\\') {
      out[n++] = c;
      continue;
    }
    switch (*s++) {
    case '"':
      out[n++] = '"';
      break;
    case '\\':
      out[n++] = '\\';
      break;
    case '/':
      out[n++] = '/';
      break;
    case 'b':
      out[n++] = '\b';
      break;
    case 'f':
      out[n++] = '\f';
      break;
    case 'n':
      out[n++] = '\n';
      break;
    case 'r':
      out[n++] = '\r';
      break;
    case 't':
      out[n++] = '\t';
      break;
    case 'u': {
      if (end - s < 4)
        goto fail;
      int hi = hex4(s);
      if (hi < 0)
        goto fail;
      s += 4;
      uint32_t cp = hi;
      if (hi >= 0xD800 && hi <= 0xDBFF) {
        if (end - s < 6 || s[0] != '\\' || s[1] != 'u')
          goto fail;
        int lo = hex4(s + 2);
        if (lo < 0xDC00 || lo > 0xDFFF)
          goto fail;
        s += 6;
        cp = 0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00);
      } else if (hi >= 0xDC00 && hi <= 0xDFFF) {
        goto fail;
      }
      n += put_utf8(out + n, cp);
      break;
    }
    default:
      goto fail;
    }
  }
  out[n] = '\0';
  ps->p = end + 1;
  return out;

fail:
  free(out);
  return NULL;
}

static const char *skip_digits(const char *s) {
  while (*s >= '0' && *s <= '9')
    s++;
  return s;
}

/*
 * strtod follows LC_NUMERIC, and lnn sets the user's locale: with a comma
 * as decimal point, "0," would parse as one number and eat the separator.
 * The span is taken from JSON's grammar and converted in the C locale.
 */
static bool parse_number(struct parser *ps, struct json_value *out) {
  const char *s = ps->p;
  if (*s == '-')
    s++;
  const char *digits = s;
  s = skip_digits(s);
  if (s == digits)
    return false;
  if (*s == '.') {
    const char *frac = ++s;
    s = skip_digits(s);
    if (s == frac)
      return false;
  }
  if (*s == 'e' || *s == 'E') {
    s++;
    if (*s == '+' || *s == '-')
      s++;
    const char *exp = s;
    s = skip_digits(s);
    if (s == exp)
      return false;
  }

  locale_t c = newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
  if (c == (locale_t)0)
    return false;
  locale_t prev = uselocale(c);
  char *end;
  double value = strtod(ps->p, &end);
  uselocale(prev);
  freelocale(c);
  if (end != s)
    return false;

  out->type = JSON_NUMBER;
  out->number = value;
  ps->p = s;
  return true;
}

static bool parse_array(struct parser *ps, struct json_value *out) {
  out->type = JSON_ARRAY;
  out->array.items = NULL;
  out->array.len = 0;
  ps->p++;
  skip_ws(ps);
  if (*ps->p == ']') {
    ps->p++;
    return true;
  }
  for (;;) {
    struct json_value *grown = realloc(
        out->array.items, (out->array.len + 1) * sizeof(*out->array.items));
    if (!grown)
      return false;
    out->array.items = grown;
    out->array.len++;
    if (!parse_value(ps, &out->array.items[out->array.len - 1]))
      return false;
    skip_ws(ps);
    if (*ps->p == ',') {
      ps->p++;
      continue;
    }
    if (*ps->p == ']') {
      ps->p++;
      return true;
    }
    return false;
  }
}

static bool parse_object(struct parser *ps, struct json_value *out) {
  out->type = JSON_OBJECT;
  out->object.members = NULL;
  out->object.len = 0;
  ps->p++;
  skip_ws(ps);
  if (*ps->p == '}') {
    ps->p++;
    return true;
  }
  for (;;) {
    skip_ws(ps);
    char *key = parse_string(ps);
    if (!key)
      return false;
    struct json_member *grown =
        realloc(out->object.members,
                (out->object.len + 1) * sizeof(*out->object.members));
    if (!grown) {
      free(key);
      return false;
    }
    out->object.members = grown;
    struct json_member *m = &out->object.members[out->object.len];
    m->key = key;
    m->value.type = JSON_NULL;
    out->object.len++;
    skip_ws(ps);
    if (*ps->p != ':')
      return false;
    ps->p++;
    if (!parse_value(ps, &m->value))
      return false;
    skip_ws(ps);
    if (*ps->p == ',') {
      ps->p++;
      continue;
    }
    if (*ps->p == '}') {
      ps->p++;
      return true;
    }
    return false;
  }
}

/* On failure out is still safe to pass to free_value. */
static bool parse_value(struct parser *ps, struct json_value *out) {
  out->type = JSON_NULL;
  if (++ps->depth > MAX_DEPTH)
    return false;
  skip_ws(ps);
  bool ok;
  switch (*ps->p) {
  case '{':
    ok = parse_object(ps, out);
    break;
  case '[':
    ok = parse_array(ps, out);
    break;
  case '"':
    out->string = parse_string(ps);
    ok = out->string != NULL;
    if (ok)
      out->type = JSON_STRING;
    break;
  case 't':
    ok = literal(ps, "true");
    out->type = JSON_BOOL;
    out->boolean = true;
    break;
  case 'f':
    ok = literal(ps, "false");
    out->type = JSON_BOOL;
    out->boolean = false;
    break;
  case 'n':
    ok = literal(ps, "null");
    break;
  default:
    ok = parse_number(ps, out);
  }
  ps->depth--;
  return ok;
}

static void free_value(struct json_value *v) {
  switch (v->type) {
  case JSON_STRING:
    free(v->string);
    break;
  case JSON_ARRAY:
    for (size_t i = 0; i < v->array.len; i++)
      free_value(&v->array.items[i]);
    free(v->array.items);
    break;
  case JSON_OBJECT:
    for (size_t i = 0; i < v->object.len; i++) {
      free(v->object.members[i].key);
      free_value(&v->object.members[i].value);
    }
    free(v->object.members);
    break;
  default:
    break;
  }
}

struct json_value *json_parse(const char *text) {
  struct json_value *v = malloc(sizeof(*v));
  if (!v)
    return NULL;
  struct parser ps = {.p = text};
  bool ok = parse_value(&ps, v);
  skip_ws(&ps);
  if (!ok || *ps.p != '\0') {
    json_free(v);
    return NULL;
  }
  return v;
}

void json_free(struct json_value *v) {
  if (!v)
    return;
  free_value(v);
  free(v);
}

const struct json_value *json_get(const struct json_value *obj,
                                  const char *key) {
  if (!obj || obj->type != JSON_OBJECT)
    return NULL;
  for (size_t i = 0; i < obj->object.len; i++)
    if (strcmp(obj->object.members[i].key, key) == 0)
      return &obj->object.members[i].value;
  return NULL;
}

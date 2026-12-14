#ifndef JSON_H
#define JSON_H

#include <stdbool.h>
#include <stddef.h>

/* Builds one flat JSON object, enough for the requests lnnd takes. */
struct json_writer {
  char *data;
  size_t len;
  size_t cap;
  bool failed;
};

void json_begin(struct json_writer *w);
void json_add_string(struct json_writer *w, const char *key, const char *val);
void json_add_uint(struct json_writer *w, const char *key, unsigned long val);
/* Returns the object, owned by the caller, or NULL if memory ran out. */
char *json_end(struct json_writer *w);

enum json_type {
  JSON_NULL,
  JSON_BOOL,
  JSON_NUMBER,
  JSON_STRING,
  JSON_ARRAY,
  JSON_OBJECT,
};

struct json_member;

struct json_value {
  enum json_type type;
  union {
    bool boolean;
    double number;
    char *string;
    struct {
      struct json_value *items;
      size_t len;
    } array;
    struct {
      struct json_member *members;
      size_t len;
    } object;
  };
};

struct json_member {
  char *key;
  struct json_value value;
};

/* Returns NULL if text is not one complete JSON value. */
struct json_value *json_parse(const char *text);
void json_free(struct json_value *v);
/* Returns NULL if obj is not an object or has no member key. */
const struct json_value *json_get(const struct json_value *obj,
                                  const char *key);

#endif /* JSON_H */

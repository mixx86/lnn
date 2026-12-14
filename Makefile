CC = cc
CFLAGS = -Wall -Wextra -Wpedantic
DEBUG_FLAGS = -O0 -g
RELEASE_FLAGS = -O2 -g

BUILD ?= debug

ifeq ($(BUILD),release)
CFLAGS += $(RELEASE_FLAGS)
else
CFLAGS += $(DEBUG_FLAGS)
endif

INCLUDE_ROOT = include
INCLUDE_DIRS = -I$(INCLUDE_ROOT) \
               $(patsubst %/, -I%,$(sort $(dir $(wildcard $(INCLUDE_ROOT)/*/))))
# gnulib and the coreutils sources ln builds on, vendored unmodified from
# coreutils 9.12 (see lib/README.md).
LIB_ROOT = lib
LIB_DIRS = -I$(LIB_ROOT) -I$(LIB_ROOT)/coreutils
# Only code built on gnulib sees its replacement headers (lib/stdio.h, ...),
# which need config.h included first; the rest of lnn uses the system ones.
LIB_USERS = src/ln
CPPFLAGS = $(INCLUDE_DIRS)
# The warnings coreutils itself turns off for gnulib.
LIB_CFLAGS = $(filter-out -Wpedantic -Wextra,$(CFLAGS)) \
             -Wno-unused-function -Wno-unused-parameter \
             -Wno-sign-compare -Wno-type-limits

TARGET = build/lnn

SRC = $(sort $(shell grep -rl --include='*.c' '[^[:space:]]' src))
LIB_SRC = $(sort $(shell grep -rl --include='*.c' '[^[:space:]]' $(LIB_ROOT)))
OBJ = $(patsubst src/%.c,build/%.o,$(SRC)) \
      $(patsubst $(LIB_ROOT)/%.c,build/$(LIB_ROOT)/%.o,$(LIB_SRC))
DEP = $(OBJ:.o=.d)

all: $(TARGET) compile_commands.json

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

$(patsubst src/%,build/%/%.o,$(LIB_USERS)): CPPFLAGS += $(LIB_DIRS)

build/$(LIB_ROOT)/%.o: $(LIB_ROOT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(LIB_CFLAGS) $(CPPFLAGS) $(LIB_DIRS) -MMD -MP -c $< -o $@

-include $(DEP)

compile_commands.json: $(SRC) $(LIB_SRC) Makefile
	@awk -v dir="$(CURDIR)" -v cc="$(CC)" -v flags="$(CFLAGS) $(CPPFLAGS)" -v userflags="$(CFLAGS) $(CPPFLAGS) $(LIB_DIRS)" -v libflags="$(LIB_CFLAGS) $(CPPFLAGS) $(LIB_DIRS)" -v users="$(LIB_USERS)" 'BEGIN { print "["; sep = ""; n = split(users, user, " ") } FNR == 1 { lib = FILENAME !~ /^src\//; f = lib ? libflags : flags; for (i = 1; i <= n; i++) if (index(FILENAME, user[i] "/") == 1) f = userflags; obj = "build/" (lib ? FILENAME : substr(FILENAME, 5)); sub(/[.]c$$/, ".o", obj); cmd = cc " " f " -MMD -MP -c " FILENAME " -o " obj; printf "%s  {\n", sep; printf "    \"directory\": \"%s\",\n", dir; printf "    \"command\": \"%s\",\n", cmd; printf "    \"file\": \"%s/%s\"\n", dir, FILENAME; printf "  }"; sep = ",\n" } END { print "\n]" }' $(SRC) $(LIB_SRC) > $@.tmp
	@mv $@.tmp $@

clean:
	rm -rf build

.PHONY: all clean compile_commands.json

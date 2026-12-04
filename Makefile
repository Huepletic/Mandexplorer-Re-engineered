OPENCL_CFLAGS := $(shell PKG_CONFIG_PATH=/usr/share/pkgconfig pkg-config --cflags OpenCL 2>/dev/null)
OPENCL_LIBS := $(shell PKG_CONFIG_PATH=/usr/share/pkgconfig pkg-config --libs OpenCL 2>/dev/null)

ifneq ($(OPENCL_LIBS),)
  EXTRA_CFLAGS := -DHAVE_OPENCL=1 $(OPENCL_CFLAGS)
  EXTRA_LIBS := $(OPENCL_LIBS)
else
  EXTRA_CFLAGS := -DHAVE_OPENCL=0
  EXTRA_LIBS :=
endif

CC = gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O3 -pthread
CFLAGS += -march=native -mtune=native -flto \
          -ffp-contract=off -fno-math-errno
LDFLAGS += -flto

PGO_DIR ?= /tmp/mandex-pgo

all:
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -oa $(wildcard src/*.c) \
	  $(LDFLAGS) -lm -lSDL2 -lSDL2_ttf -lmpfr -lgmp $(EXTRA_LIBS)

# Two-phase PGO.  pgo-gen builds the instrumented binary `a`; run the
# training scenes with it, then pgo-use rebuilds `a` with the profile.
# PGO_DIR must be a dedicated directory (it is removed by pgo-gen).
pgo-gen:
	@test -n "$(PGO_DIR)" && test "$(PGO_DIR)" != "/" || \
	  { echo "PGO_DIR must be a dedicated directory" >&2; exit 1; }
	rm -rf $(PGO_DIR)
	mkdir -p $(PGO_DIR)
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -fprofile-generate=$(PGO_DIR) \
	  -fprofile-update=atomic -oa $(wildcard src/*.c) \
	  $(LDFLAGS) -lm -lSDL2 -lSDL2_ttf -lmpfr -lgmp $(EXTRA_LIBS)

pgo-use:
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -fprofile-use=$(PGO_DIR) \
	  -fprofile-correction -oa $(wildcard src/*.c) \
	  $(LDFLAGS) -lm -lSDL2 -lSDL2_ttf -lmpfr -lgmp $(EXTRA_LIBS)

clean:
	rm -f a

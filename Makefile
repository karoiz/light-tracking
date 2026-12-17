# light-tracking
#
#   make                 build ./light-tracking with the default compiler
#   make test            build and run the unit tests (host compiler)
#   make install         install to $(DESTDIR)$(PREFIX)/sbin
#   make CC=<cross-gcc>  cross-compile (see scripts/build-to-bin for the OpenWrt SDK)

CC ?= cc
CFLAGS ?= -Os -Wall -Wextra
PREFIX ?= /usr
DESTDIR ?=

PROG = light-tracking
SRC = src/main.c src/bh1750.c src/tracker.c
HDR = src/bh1750.h src/tracker.h

all: $(PROG)

$(PROG): $(SRC) $(HDR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC)

tests/test_tracker: tests/test_tracker.c src/tracker.c src/tracker.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ tests/test_tracker.c src/tracker.c

test: tests/test_tracker
	./tests/test_tracker

install: $(PROG)
	install -d $(DESTDIR)$(PREFIX)/sbin
	install -m 0755 $(PROG) $(DESTDIR)$(PREFIX)/sbin/$(PROG)

clean:
	rm -f $(PROG) tests/test_tracker

.PHONY: all test install clean

CC = clang
CFLAGS = -std=c11 -Wall -Wextra -Werror
LIBS = -framework IOKit -framework CoreFoundation
PREFIX ?= /usr/local

.PHONY: all clean install test

all: bin/capslock

bin/capslock: src/main.c
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

clean:
	rm -rf bin

install: bin/capslock
	install -d $(PREFIX)/bin
	install -m 755 bin/capslock $(PREFIX)/bin/capslock

test: bin/capslock
	sh tests/cli.sh

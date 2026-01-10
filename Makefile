CC=gcc
CFLAGS=-O2 -Wall -Wextra -pedantic -std=c99 -D_POSIX_C_SOURCE=200809L
LDFLAGS=

all: sphinx sphinx1 sphinx2 sphinx3 sphinx4

sphinx: src/sphinx.c
	$(CC) $(CFLAGS) -Iinclude -o $@ $<

sphinx1: src/sphinx1.c
	$(CC) $(CFLAGS) -o $@ $<

sphinx2: src/sphinx2.c
	$(CC) $(CFLAGS) -o $@ $<

sphinx3: src/sphinx3.c
	$(CC) $(CFLAGS) -o $@ $<

sphinx4: src/sphinx4.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f sphinx sphinx1 sphinx2 sphinx3 sphinx4

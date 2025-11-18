CC=gcc
CFLAGS=-O2 -Wall -Wextra -std=gnu11
LDFLAGS=

all: sigio_server sigio_chat sigio_rt

sigio_server: sigio_server.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

sigio_chat: sigio_chat.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

sigio_rt: sigio_rt.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f sigio_server sigio_chat sigio_rt

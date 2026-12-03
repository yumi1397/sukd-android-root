CC ?= gcc
CFLAGS ?= -O2 -static -Wall

all: sukd su cmdc

sukd: src/sukd.c
	$(CC) $(CFLAGS) -o $@ $<

su: src/suc.c
	$(CC) $(CFLAGS) -o $@ $<

cmdc: src/cmdc.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f sukd su cmdc

.PHONY: all clean
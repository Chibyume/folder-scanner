CC = gcc
CFLAGS = -Wall -Wextra -g -O2 -pthread

all: scanner indexer query

scanner: src/scanner.c src/queue.c src/dupes.c src/common.h src/queue.h src/dupes.h
	$(CC) $(CFLAGS) -o $@ src/scanner.c src/queue.c src/dupes.c

indexer: src/indexer.c src/common.h
	$(CC) $(CFLAGS) -o $@ src/indexer.c

query: src/query.c src/common.h
	$(CC) $(CFLAGS) -o $@ src/query.c

run: all
	[ -d testdata ] || bash tests/make_testdata.sh
	./scanner testdata -t 4 | ./indexer index.txt
	./query index.txt operating systems threads

clean:
	rm -f scanner indexer query index.txt dupes.txt

.PHONY: all run clean
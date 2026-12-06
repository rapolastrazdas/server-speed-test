CC     := gcc
LIBS   := -lcurl -lcjson -lm
CFLAGS := -Wall -Wextra -Iinclude

.PHONY: build clean run test

build: bin/speedtest

bin/speedtest: $(patsubst src/%.c, obj/%.o, $(wildcard src/*.c)) | bin
	@echo "Linking executable: $@"
	$(CC) $^ -o $@ $(LIBS)
	@echo "Build successful! Execute using: ./$@"

obj/%.o: src/%.c | obj
	@echo "Compiling: $<"
	$(CC) $(CFLAGS) -c $< -o $@

bin obj:
	mkdir -p $@

run: build
	./bin/speedtest

clean:
	rm -rf obj/* bin/*

# --- Vienetų testai (CMocka) ---
# Kiekvienas tests/test_*.c sukompiliuojamas su visais src/*.c, išskyrus main.c
# ir failus, kuriuos testas pats įtraukia (#include "../src/x.c").
TEST_SRCS := $(wildcard tests/test_*.c)
TEST_BINS := $(patsubst tests/%.c, bin/tests/%, $(TEST_SRCS))

bin/tests/%: tests/%.c $(wildcard src/*.c) $(wildcard include/*.h) | bin/tests
	$(CC) $(CFLAGS) $< $(filter-out src/main.c $(shell grep -oE 'src/[A-Za-z0-9_]+\.c' $<), $(wildcard src/*.c)) \
		-o $@ -lcmocka $(LIBS) -pthread

bin/tests:
	mkdir -p $@

test: $(TEST_BINS)
	@rc=0; for t in $(TEST_BINS); do echo "=== $$t"; ./$$t || rc=1; done; exit $$rc

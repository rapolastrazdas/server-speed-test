CC     := gcc
LIBS   := -lcurl -lcjson -lm
CFLAGS := -Wall -Wextra -Iinclude

.PHONY: build clean run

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
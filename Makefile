# Makefile — Recall
# Comenzi: make (compilează), make run, make test, make clean

CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g -Isrc

SRC   = $(wildcard src/*.c)
TESTS = $(wildcard tests/*.c)

all: recall

recall: $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

run: recall
	./recall

# Testele vin la tichetele următoare. Până atunci, make test doar anunță asta.
test:
ifeq ($(strip $(TESTS)),)
	@echo "Niciun test inca (tests/ e gol)."
else
	$(CC) $(CFLAGS) -o test_runner $(filter-out src/main.c,$(SRC)) $(TESTS)
	./test_runner
endif

clean:
	rm -f recall test_runner

.PHONY: all run test clean

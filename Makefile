# Makefile — Recall
# Comenzi: make (compilează), make run, make test, make asan, make clean

CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g -Isrc

SRC     = $(wildcard src/*.c)
HDR     = $(wildcard src/*.h)
LIB_SRC = $(filter-out src/main.c,$(SRC))
TESTS   = $(wildcard tests/*.c)

all: recall

recall: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $(SRC)

run: recall
	./recall

test: $(LIB_SRC) $(TESTS)
	$(CC) $(CFLAGS) -o test_runner $(LIB_SRC) $(TESTS)
	./test_runner

# Testele cu AddressSanitizer + UBSan: prind depășiri de buffer și pointeri greșiți.
# Pe macOS, scurgerile de memorie se verifică cu: leaks --atExit -- ./test_runner
asan: CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
asan: clean test

clean:
	rm -rf recall test_runner *.dSYM tests/tmp_date

.PHONY: all run test asan clean

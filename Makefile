# Makefile — Recall
# Comenzi: make (compilează), make run, make test, make asan, make clean

CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g -Isrc -Iexternal/cJSON

SRC     = $(wildcard src/*.c)
HDR     = $(wildcard src/*.h)
LIB_SRC = $(filter-out src/main.c,$(SRC))
TESTS   = $(wildcard tests/*.c)
# biblioteca externă cJSON (sursa oficială, v1.7.19)
CJSON   = external/cJSON/cJSON.c
# biblioteci de sistem: matematică și libcurl (pentru importul cu AI)
LDLIBS  = -lm -lcurl

all: recall

recall: $(SRC) $(HDR) $(CJSON)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(CJSON) $(LDLIBS)

run: recall
	./recall

test: $(LIB_SRC) $(TESTS) $(CJSON)
	$(CC) $(CFLAGS) -o test_runner $(LIB_SRC) $(CJSON) $(TESTS) $(LDLIBS)
	./test_runner

# Testele cu AddressSanitizer + UBSan: prind depășiri de buffer și pointeri greșiți.
# Pe macOS, scurgerile de memorie se verifică cu: make test && leaks --atExit -- ./test_runner
asan: CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
asan: clean test

clean:
	rm -rf recall test_runner *.dSYM tests/tmp_date

.PHONY: all run test asan clean

CC=gcc
RELEASE_FLAGS = -O2
DEV_FLAGS = -O0 -g3
TEST_FLAGS = -O0 -g3
CFLAGS = -std=c99 -Wall -Wextra -I ./src/headers -I ./src

run: build-dev
	out/dev

build-release: src/*
	mkdir -p out
	$(CC) ${CFLAGS} ${RELEASE_FLAGS} -o out/release src/main.c

build-dev: src/*
	mkdir -p out
	$(CC) ${CFLAGS} ${DEV_FLAGS} -o out/dev src/main.c 

out/test_%.o: src/test_%.c src/*

test_%: out/test_%.o
	$<

out/ts/parser.c: src/grammar.js
	tree-sitter generate $< -o out/ts

out/libtree-sitter-c.so: out/ts/parser.c
	$(CC) -shared -fPIC $< -o $@

out/test_tree_sitter: src/test_tree_sitter.c src/* out/libtree-sitter-c.so
	$(CC) ${CFLAGS} ${DEV_FLAGS} -ltree-sitter -Wl,-R./out -L./out -ltree-sitter-c $< -o $@

test_tree_sitter: out/test_tree_sitter
	mkdir -p out
	out/test_tree_sitter

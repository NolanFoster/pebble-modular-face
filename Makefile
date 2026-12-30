TEST_DIR := build-test
TEST_BIN := $(TEST_DIR)/test_layout

.PHONY: test-c clean-test

test-c:
	mkdir -p $(TEST_DIR)
	cc -std=c99 -Wall -Wextra -g -Itest/c/unity -Isrc/c src/c/layout.c test/c/test_layout.c test/c/unity/unity.c -o $(TEST_BIN)
	./$(TEST_BIN)

clean-test:
	rm -rf $(TEST_DIR)

DEPS = allocator.h
SRC = allocator.c
LIB = liballocator.so
TEST_SRC = testharness.c
TEST = testharness

CC = gcc

all: $(LIB) $(TEST)

$(LIB): $(SRC) $(DEPS)
	$(CC) -shared -fPIC $< -o $@

$(TEST): $(TEST_SRC) $(LIB)
	$(CC) $< ./$(LIB) -o $@

test: all
	./$(TEST)

clean: 
	rm -f $(LIB) $(TEST)


DEPS = allocator.h
SRC = allocator.c
LIB = liballocator.so
TEST_SRC = testharness.c
TEST = testharness

CC = gcc

all: $(LIB) $(TEST) experiments

$(LIB): $(SRC) $(DEPS)
	$(CC) -shared -fPIC $< -o $@

$(TEST): $(TEST_SRC) $(LIB)
	$(CC) $< ./$(LIB) -o $@

experiments: experiments.c $(LIB)
	$(CC) $< ./$(LIB) -o $@

test: all
	./$(TEST) tests/00_smoke.test
	./$(TEST) tests/01_alignment_sizes.test
	./$(TEST) tests/02_bounds_and_zero.test
	./$(TEST) tests/03_multiple_isolation.test
	./$(TEST) tests/04_reuse_and_coalescing.test
	./$(TEST) tests/05_invalid_free.test
	./$(TEST) tests/06_payload_fault_detection.test
	./$(TEST) tests/07_fault_containment.test
	./$(TEST) tests/08_memory_pressure.test
	./$(TEST) tests/09_degraded_operation.test
	./$(TEST) tests/10_storm_demo.test
	./experiments

clean: 
	rm -f $(LIB) $(TEST) experiments


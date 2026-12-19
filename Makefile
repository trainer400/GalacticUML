MAKEFLAGS += --no-print-directory

.PHONY: all build tests test run-tests clean

all build: tests

tests:
	cmake -S . -B build
	cmake --build build
	./build/GalacticUML-tests $(TEST_ARGS)

clean:
	cmake -E remove_directory build

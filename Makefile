MAKEFLAGS += --no-print-directory

.PHONY: all build configure run tests clean

all build: tests

configure:
	cmake -S . -B build

run: configure
	cmake --build build --target GalacticUML
	./build/GalacticUML

tests: configure
	cmake --build build
	./build/GalacticUML-tests $(TEST_ARGS)

clean:
	cmake -E remove_directory build

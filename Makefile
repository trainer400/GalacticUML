MAKEFLAGS += --no-print-directory

.PHONY: all build configure run view-test tests clean

all build: tests

configure:
	cmake -S . -B build

run: configure
	cmake --build build --target GalacticUML
	./build/GalacticUML

view-test: configure
	cmake --build build --target GalacticUML-view-test
	./build/GalacticUML-view-test

tests: configure
	cmake --build build
	./build/GalacticUML-tests $(TEST_ARGS)

clean:
	cmake -E remove_directory build

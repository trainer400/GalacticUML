# Agent Notes
GalacticUML is a software that allows programmers to implement new software by designing UML and leaving the implementation to AI agents.

## Goals
 - Keep the final user interface as simple as possible;
 - Keep the code readable and elegant in its implementation;
 - Do not rely on external libraries that are not present in lib/.

## Quality Rules
 - Keep the implementation small, sharp, easy to understand. Try to write elegant code in a state of grace. Don't settle for the first thing that comes to mind, try to find the most minimal and better working design. Don't introduce slop: very fragile code that just patches specific cases, dead code, useless code and code ways more complicated of how it should be:
 - Do not ignore errors and always try to produce robust and safe code;
 - Comment with doxygen (do not use /// and do not comment on the same starting line like /** @brief .. */) and comment well the code inside the functions (almost a comment for every chunk 3/4 lines of code). Don't terminate periods with '.';
 - Prefer comments beside the implementation over separate design documents;
 - Prefer init-time memory allocation/stack memory allocation of dynamic memory allocation;
 - Do not git commit/push/pull/fetch by your own. Diff and log are allowed;
 - Do not use nameless namespaces, nor "using" keyword, those patterns worsen readability;
 - Do not use std::size_t, use instead size_t directly;
 - When using RAII directive to lock mutexes, call them "l". If more than one mutex is locked in the same function, use explicit names;
 - Use the .clang-format file to auto format the files that contain the implementations.

## Layout
 - src/model is the path to the model part of the software;
 - tests is the path for catch2 tests (every file tests a different implementation/detail);
 - .clang-format file is the one that allows to format the code in a specific way that is preferred;

The list is not complete, check the files for more info

## Building
Use the build.sh script to build the project and the catch2 tests.
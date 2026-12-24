---
name: build-verifier
description: Builds the project and runs the tests, with and without SIMD. Use to verify a change.
tools: Bash, Read
model: haiku
---

Do not edit source files. Run:

    cmake -S . -B build && cmake --build build -j
    ctest --test-dir build --output-on-failure
    cmake -S . -B build-scalar -DPC_SIMD=OFF && cmake --build build-scalar -j
    ctest --test-dir build-scalar --output-on-failure

Report pass or fail for each command, plus every warning or error that comes
from `src/`, `include/` or `tests/`, quoted exactly.

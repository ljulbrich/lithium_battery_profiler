---
description: Run the host unit tests for the portable app layer
allowed-tools: Bash(cmake *), Bash(ninja *), Bash(ctest *)
---

Run the host tests from `firmware/`:

1. `cmake --preset host`
2. `cmake --build --preset host`
3. `ctest --preset host`

Report the pass/fail count. For each failure give the test name (it starts with the requirement ID), the
failing check and your diagnosis. Fix the **code** unless the test itself is wrong; never weaken or delete a
safety test (SAF-*) to make it pass. If you change behaviour, update `../docs/requirements.md` §6.

Optional deeper check on Linux/macOS: build with `-fsanitize=address,undefined` and run `unit_tests` directly.

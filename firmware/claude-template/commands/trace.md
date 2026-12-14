---
description: Check that every requirement is covered by a test or a stated verification method
allowed-tools: Read, Grep, Glob
---

Compare `../docs/requirements.md` with the tests in `tests/`:

1. List every requirement whose verification method includes **T** (automated test) and show which host tests
   cover it. Test names start with the ID, for example `test_SAF_007_...`.
2. Flag requirements marked **T** that have no test, and tests whose ID does not exist in the requirements.
3. Check the verification matrix in §6 against the tests that actually exist.
4. List requirements marked F, M, S or I (hardware, measurement, simulation, inspection) as "needs the user",
   without judging them.

Output a short table of gaps. If you update §6 of the requirements file, say what you changed.

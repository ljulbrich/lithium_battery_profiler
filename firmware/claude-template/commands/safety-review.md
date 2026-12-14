---
description: Review the current changes against the firmware safety rules
allowed-tools: Bash(git diff*), Bash(git status*), Read, Grep, Glob
---

Use the `firmware-safety-reviewer` agent to review the uncommitted changes (`git diff` and `git status`).
If there are none, review the whole `app/` directory and `bsp/src/port_stm32.c`.

Return a short report: findings ordered by severity, each with file:line, which rule or requirement
(SAF-*, SYS-*, MEAS-*, or the rules in `CLAUDE.md`) it affects, and a concrete fix. Say "no findings" if there
are none, and list what you could **not** check (anything that needs hardware).

# Claude Code template: one manual step

These files belong in a folder named `.claude` next to `firmware/CLAUDE.md`, but the tool that copied this
project to your computer is not allowed to write into any folder called `.claude`. So they arrive here instead.

**Rename this folder from `claude-template` to `.claude`** (File Explorer will not let you type a leading dot
in some views; in PowerShell: `Rename-Item claude-template .claude`, run inside `firmware/`).
Then delete this README, or leave it; Claude Code ignores it.

Look at `settings.json` before you rename it: it decides what Claude Code may run without asking. As
delivered it allows builds, tests and read-only git; it asks before flashing, committing, pushing, or editing
the linker script, pin map or HAL config; it denies force-push, hard reset and `rm -rf`.

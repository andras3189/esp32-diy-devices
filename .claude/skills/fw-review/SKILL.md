---
name: fw-review
description: Review the changes of the firmware projects (ESP32 firmware, shared modules, tests) since a given commit, tag or ref, including uncommitted changes, with a checklist for long-running embedded devices. Use when the user asks to review firmware changes since a commit or release.
argument-hint: <commit|tag|ref> [path]
context: fork
agent: general-purpose
allowed-tools: Read, Grep, Glob, Bash(git diff:*), Bash(git log:*), Bash(git show:*), Bash(git status:*), Bash(git rev-parse:*), Bash(git ls-files:*), Bash(ls:*), Bash(platformio/test/run-native.sh:*)
---

# Firmware review

Arguments: `$ARGUMENTS`

- The first argument is the base: a commit hash, tag or any git ref. If it is missing or `git rev-parse --verify <base>^{commit}`
  fails, stop and report that a valid base is needed (show the last few tags with `git tag --sort=-creatordate | head`).
- The optional second argument narrows the review to a path in the repository. Without it the scope is the whole
  repository.

Run every command from the repository root (`git rev-parse --show-toplevel`).

## 1. Collect the changes

The review covers committed **and** uncommitted changes, so diff against the working tree (`git diff <base>`, not
`<base>..HEAD`). Pathspec for the default scope, third-party and generated code excluded:

```
-- . ':!documentation/site' ':!**/managed_components/**' ':!platformio/modules/minimp3'
```

1. `git log --oneline <base>..HEAD -- <scope>` for the commit messages (the intent of the changes).
2. `git status --short -- <scope>` for uncommitted and untracked files. Untracked files are not in `git diff`: read them
   whole.
3. `git diff --stat <base> -- <scope>`, then group the changed files by project (`platformio/<project>`),
   shared module (`platformio/modules/<module>`), tests, documentation and other. A module change affects
   every project whose `lib/` symlinks it: find them with `ls -l platformio/*/lib`.
4. Read the diff per group. Read the surrounding code too, not only the hunks: most embedded bugs are in how the changed
   code interacts with callers, other tasks and the module lifecycle.

## 2. Review

Go through `.claude/skills/fw-review/checklist.md` for every changed C/C++ file, plus the project rules in
`platformio/CLAUDE.md` and `.claude/rules/cpp.md`. Formatting is handled by a hook: do not report it.

Verify each finding before reporting it: read the code that would trigger it and describe the concrete scenario. Drop
findings that you cannot tie to a scenario. Do not report style preferences or things the change did not touch, except a
pre-existing bug that the change makes more likely.

If a changed module has a native test suite (`platformio/test/test/test_<suite>`), run it with
`platformio/test/run-native.sh <suite>` and report failures with their output. Never run `pio` or
`platformio`.

## 3. Report

Write the report in Hungarian; keep identifiers, file paths and code in their original form.

1. **Scope**: base, number of commits, whether uncommitted changes were included, the affected projects and modules.
2. **Findings**, most severe first. For each: severity (`kritikus` = crash, hang, data loss, bricked device or security
   issue; `fontos` = wrong behaviour or degradation over long uptime; `apró` = minor), `file:line`, what is wrong, the
   concrete failure scenario, and a suggested fix in one or two sentences.
3. **User-visible changes**: MQTT topics or payload fields, settings (names, defaults, NVS keys), web pages and endpoints
   that changed. Mark the breaking ones (OpenHAB things and items in `../openhab-project/openhab/conf` or saved settings on deployed devices
   stop working).
4. **Tests**: suites run and their result; changed platform independent logic without a test.
5. **Not checked**: anything left out (e.g. files too large, hardware dependent behaviour that needs a device test).

Do not modify any file.

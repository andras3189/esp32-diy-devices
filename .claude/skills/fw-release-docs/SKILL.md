---
name: fw-release-docs
description: Update the English and Hungarian device documentation (documentation/docs) to the user-visible firmware changes since the last firmware release. Use when the user asks to update the device documentation before a firmware release.
argument-hint: "[commit|tag|ref]"
allowed-tools: Read, Grep, Glob, Edit, Write, Bash(git diff:*), Bash(git log:*), Bash(git show:*), Bash(git status:*), Bash(git rev-parse:*), Bash(git describe:*), Bash(git tag --list:*), Bash(ls:*), Bash(documentation/build.sh)
---

# Documentation update for a release

Arguments: `$ARGUMENTS`

- Base: the argument if given, otherwise the last release tag of any device:
  `git describe --tags --abbrev=0 --match '*/v*'`. The documentation site is shared by all devices and every
  release updates it to the whole code, so the changes before the last release of any device are already documented.
  If there is no such tag or `git rev-parse --verify <base>^{commit}` fails, stop and show `git tag --list`.
- Run every command from the repository root. Do not commit: the user reviews and commits.

The documentation describes the current behaviour of the devices for their users. The source of truth is the code: every
value written in the documentation (defaults, ranges, units, limits, topic and field names) must be checked in the code.

## 1. Collect the user-visible changes

Diff against the working tree, so uncommitted changes are included:

```
git log --oneline <base>..HEAD -- platformio
git diff --stat <base> -- platformio ':!platformio/test' ':!**/managed_components/**' ':!platformio/modules/minimp3'
```

The shared modules are symlinked into `platformio/<project>/lib`; git does not follow symlinks, so read their
changes under `platformio/modules/<module>`.

Read the diffs and list the changes a device user or an MQTT consumer can notice:
- MQTT: topics, commands, payload fields, units, publication intervals.
- Settings: sections, names, defaults, ranges, validation; settings lost after an upgrade.
- Web portal: pages, menu items, endpoints, content of `/info`.
- Behaviour: timings, limits, error handling, LEDs and buttons, firmware update.
- Devices: which modules a device has (`ls -l platformio/<project>/lib`), and the build flags of its release
  environments (listed in `platformio/release-projects.sh`) in the project's `platformio.ini`; hardware
  variants, pins.

Ignore refactorings, tests and logging details that change nothing visible.

Also check what the documentation already covers: `git diff <base> -- documentation/docs`.

## 2. Update the pages

Page structure (`documentation/docs/<en|hu>/`):
- `modules/<module>.md`: MQTT interface, settings, operation and `/info` section of a module.
- `devices/<device>.md`: hardware and the list of included modules of a device variant.
- `settings/index.md`, `how-to/*.md`, `capabilities.md` (limits like memory, log size, file sizes), `index.md`.

Rules:
- Update `en` and `hu` together: the same pages, sections and facts. Write the Hungarian text with correct accents; keep
  identifiers, topic names and code in their original form.
- The web portal is bilingual: use its labels (sections, settings, `/info` fields) from
  `platformio/modules/i18n/Messages.cpp`, the English text on the `en` pages and the Hungarian text on the
  `hu` pages.
- Describe the current behaviour, not the change: no "new", "now", "since vX". The changes go into the release notes.
- Follow the style of the surrounding text (headings, `* **Name:** description` lists, example payloads).
- A new page goes into the `nav` of both `documentation/mkdocs.en.yml` and `mkdocs.hu.yml` (Hungarian title in
  the hu config), and is linked from the related overview and device pages.
- Remove documentation of removed features.

## 3. Check

Run `documentation/build.sh` (mkdocs `--strict`: fails on broken links and missing nav pages) and fix the
errors.

## 4. Report

In Hungarian:
1. The base used.
2. The changed pages with a one-line summary each.
3. User-visible changes left undocumented, and why.
4. Open questions: anything that could not be verified in the code (e.g. hardware behaviour).

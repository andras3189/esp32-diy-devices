---
name: fw-release-notes
description: Write the release notes of a firmware release (audio-player, button-box) into the ../firmware-releases repository from the changes since the previous release of the device. Use when the user asks for release notes or a changelog of a firmware release.
argument-hint: "<project|all> [commit|tag|ref]"
allowed-tools: Read, Grep, Glob, Edit, Bash(git diff:*), Bash(git log:*), Bash(git show:*), Bash(git status:*), Bash(git rev-parse:*), Bash(git describe:*), Bash(git tag --list:*), Bash(ls:*)
---

# Release notes

Arguments: `$ARGUMENTS`

- First argument: a project directory under `platformio` (`audio-player`, `button-box`) or `all`.
- The project configuration (release folder, tag name, hardware variants and their PlatformIO environments) is in
  `platformio/release-projects.sh`.
- Base of a project: the second argument if given (only with a single project), otherwise the previous release tag of the
  device: `git describe --tags --abbrev=0 --match '<tag name>/*'`. If that is the tag of the version being
  released (already tagged), use the tag before it: the same command with `<that tag>^` at the end. With `all`, every
  project has its own base.
  The button box releases up to v1.3.0 are tagged `control-box/*`: for it, add `--match 'control-box/*'` too.
  A device released alone gets the changes released earlier in the other device too: they are new for its users. If there
  is no such tag, show `git tag --list` and ask.
- The version is `firmware_version` in `platformio/<project>/platformio.ini`. If it is not a release version
  (`X.Y.Z`, no `-dev`), tell the user and stop.
- Run every command from the repository root. Do not commit: the user reviews and commits.

## 1. Collect the changes

The firmware of a project is its own code and the shared modules linked into its `lib/`. The links are symlinks
(`ls -l platformio/<project>/lib`) and git does not follow them, so diff the modules at their real path,
`platformio/modules/<module>`. Diff against the working tree, so uncommitted changes are included:

```
git log --oneline <base>..HEAD -- platformio/<project> platformio/modules/<module>...
git diff <base> -- platformio/<project> platformio/modules/<module>... ':!**/managed_components/**'
```

If the project directory was renamed since the base (`clock` → `audio-player`, `yeelight-controller` → `button-box`),
add the old path to both commands, so the diff shows the renamed files as renames, not as new files.

Read the diffs, not only the commit messages. Keep the changes a device user or an MQTT consumer can notice; leave out
refactorings, tests and changes of code not in this project's firmware. If a change applies only to some hardware variants
(e.g. a sensor that only some variants have, see the build flags of the release environments in `platformio.ini`), name
the variants.

## 2. Write the release notes

File: `../firmware-releases/<release folder>/README.md`, in English. If a `### vX.Y.Z` section of this version already
exists, update it; otherwise add it at the top of the `## Changelog`, followed by `---` before the previous version, in the
format of the latest existing entries:

```
### vX.Y.Z

#### New Features
- **Short Title:** What the user gets and where (web portal page, setting section, MQTT topic), defaults included ([Documentation](<link>)).

#### Fixes & Improvements
- **Short Title:** What went wrong for the user before, and what happens now.

#### Upgrade Notes & Rollback
- Upload the `.bin` file for your hardware variant via the device web portal (`http://<DEVICE_IP>/update`), and do not unplug the device in the first minute after the update.
- Everything the user has to do or should know after upgrading: settings to enable, changed defaults or behaviour.
- **Breaking (MQTT):** changed or removed topics and fields, with what to update (e.g. openHAB items, rules).
```

- Leave out an empty subsection, except *Upgrade Notes & Rollback*.
- Write for device users: the effect, not the implementation. Name MQTT topics and fields exactly as the firmware sends
  them, and web portal pages, sections and settings by their English label in
  `platformio/modules/i18n/Messages.cpp`.
- Documentation links point to the published English pages: `https://andras3189.github.io/v1/en/<page path without .md>/`
  (`<folder>/index.md` is `<folder>/`), with `#<heading anchor>` if needed. Check that the page and the heading exist in `documentation/docs/en`.
- Mark every change that breaks MQTT consumers or loses saved settings as **Breaking**.

Also set the device's *Latest Version* in the table of `../firmware-releases/README.md`, and add a new hardware variant to
the *Hardware Variants* table of the device README.

## 3. Release of a single device

When not every project is released, check the modules the released project shares with the other projects of
`release-projects.sh` (linked in their `lib/` too; the `test` project does not count): a user-visible change in them since the other project's previous release tag is documented on the
shared documentation site, but missing from the other device's released firmware. Warn about each such change and suggest
releasing the other devices too.

## 4. Report

In Hungarian: the base of each project, the written notes in short, the changes left out on purpose, the warnings of
step 3, and the open questions (anything not verifiable in the code).

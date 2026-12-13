#!/usr/bin/env bash
# PostToolUse hook: formats the edited C/C++ file of the PlatformIO projects with clang-format (the nearest
# .clang-format is used). Does nothing when clang-format is not installed.
file=$(jq -r '.tool_input.file_path // empty')
case "$file" in
  */platformio/*.cpp | */platformio/*.h | */platformio/*.c) ;;
  *) exit 0 ;;
esac
case "$file" in
  */.pio/* | */minimp3/*) exit 0 ;;
esac
if command -v clang-format >/dev/null && [[ -f $file ]]; then
  clang-format -i "$file"
fi
exit 0

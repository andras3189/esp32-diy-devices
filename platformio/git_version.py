Import("env")
import subprocess

# Read the custom firmware version from platformio.ini
fw_version = env.GetProjectOption("firmware_version", "1.0.0")

try:
    # Just get the short commit hash
    ret = subprocess.run(['git', 'rev-parse', '--short', 'HEAD'],
                         stdout=subprocess.PIPE, text=True, check=True)
    commit_hash = ret.stdout.strip()
except Exception:
    commit_hash = "unknown"

# Combine them
full_version = f"{fw_version}-{commit_hash}"

# Add as a C++ macro
env.Append(CPPDEFINES=[
  ("FIRMWARE_VERSION", "\\\"" + full_version + "\\\"")
])

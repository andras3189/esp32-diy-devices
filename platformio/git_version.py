Import("env")
import subprocess

# Read the project name and firmware version from platformio.ini
project_name = env.GetProjectOption("project_name", "")
fw_version = env.GetProjectOption("firmware_version", "1.0.0")

try:
    # Just get the short commit hash
    ret = subprocess.run(['git', 'rev-parse', '--short', 'HEAD'],
                         stdout=subprocess.PIPE, text=True, check=True)
    commit_hash = ret.stdout.strip()
except Exception:
    commit_hash = "unknown"

# Combine them
if project_name:
    full_version = f"{project_name} {fw_version}-{commit_hash}"
else:
    full_version = f"{fw_version}-{commit_hash}"

# Add as a C++ macro
env.Append(CPPDEFINES=[
  ("FIRMWARE_VERSION", "\\\"" + full_version + "\\\"")
])

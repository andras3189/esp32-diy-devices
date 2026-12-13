# Release configuration of the firmware projects, sourced by build.sh, copy-firmware.sh and create-git-tag.sh.

PIO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RELEASES_REPO="$(cd "$PIO_DIR/../.." && pwd)/firmware-releases"

ALL_PROJECTS=(audio-player yeelight-controller)
# Folder in the firmware-releases repository
declare -A RELEASE_DIR=([audio-player]=audio-player [yeelight-controller]=button-box)
# Git tag: <tag name>/v<version>
declare -A TAG_NAME=([audio-player]=audio-player [yeelight-controller]=control-box)
declare -A TAG_TITLE=([audio-player]="Audio player" [yeelight-controller]="Control box")
# Release environments as <PlatformIO environment>:<hardware variant folder>
declare -A RELEASE_ENVS=(
  [audio-player]="esp32_s3_perfboard_prototype:v0 esp32_s3_pcb:v1 esp32_s3_pcb_no_sht40:v1s"
  [yeelight-controller]="esp32_prod:v1"
)

# Sets PROJECTS from the command line argument: a project name or "all".
select_projects() {
  if [[ ${1:-} == all ]]; then
    PROJECTS=("${ALL_PROJECTS[@]}")
  elif [[ -n ${1:-} && -n ${RELEASE_DIR[$1]:-} ]]; then
    PROJECTS=("$1")
  else
    echo "Usage: $0 <project|all>, projects: ${ALL_PROJECTS[*]}" >&2
    exit 1
  fi
}

# Prints a value of the [env] section of the project's platformio.ini, e.g. ini_value audio-player firmware_version
ini_value() {
  sed -n -E "s/^$2 *= *//p" "$PIO_DIR/$1/platformio.ini"
}

# Prints the firmware version of the project, or fails if it is not a release version.
release_version() {
  local version
  version="$(ini_value "$1" firmware_version)"
  if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "$1: firmware_version '$version' in platformio.ini is not a release version (X.Y.Z)" >&2
    return 1
  fi
  echo "$version"
}

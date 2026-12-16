#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODE="auto"
PREFIX=""
FORCE=0
CHECK_ONLY=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --user)
            MODE="user"
            shift
            ;;
        --system)
            MODE="system"
            shift
            ;;
        --prefix)
            PREFIX="$2"
            shift 2
            ;;
        --force)
            FORCE=1
            shift
            ;;
        --check)
            CHECK_ONLY=1
            shift
            ;;
        -h|--help)
            echo "Usage: $0 [--user | --system | --prefix <dir>] [--force] [--check]"
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

SRC_BIN="${SCRIPT_DIR}/bin"
if [[ ! -f "${SRC_BIN}/synapsecode" && -f "${SCRIPT_DIR}/synapsecode" ]]; then
    SRC_BIN="${SCRIPT_DIR}"
fi

SRC_RES="${SCRIPT_DIR}/share/synapsecode/resources"
if [[ ! -d "${SRC_RES}" && -d "${SCRIPT_DIR}/resources" ]]; then
    SRC_RES="${SCRIPT_DIR}/resources"
fi

SRC_VER="${SCRIPT_DIR}/share/synapsecode/VERSION"
if [[ ! -f "${SRC_VER}" && -f "${SCRIPT_DIR}/VERSION" ]]; then
    SRC_VER="${SCRIPT_DIR}/VERSION"
fi

PACKAGE_VERSION="unknown"
if [[ -f "${SRC_VER}" ]]; then
    PACKAGE_VERSION="$(tr -d '[:space:]' < "${SRC_VER}")"
fi

detect_existing_prefix() {
    local candidates=()
    if command -v synapsecode >/dev/null 2>&1; then
        local resolved_bin
        resolved_bin="$(readlink -f "$(command -v synapsecode)" 2>/dev/null || command -v synapsecode)"
        local bin_parent
        bin_parent="$(dirname "$resolved_bin")"
        if [[ "$(basename "$bin_parent")" == "bin" ]]; then
            candidates+=("$(dirname "$bin_parent")")
        fi
    fi
    candidates+=("${HOME}/.local" "/usr/local" "/usr")

    for dir in "${candidates[@]}"; do
        if [[ -x "${dir}/bin/synapsecode" ]]; then
            echo "${dir}"
            return 0
        fi
    done
    return 1
}

EXISTING_PREFIX=""
if [[ -z "${PREFIX}" && "${MODE}" == "auto" ]]; then
    if EXISTING_PREFIX="$(detect_existing_prefix)"; then
        if [[ "${EXISTING_PREFIX}" == "/usr" ]] && command -v dpkg >/dev/null 2>&1 && dpkg -S "${EXISTING_PREFIX}/bin/synapsecode" >/dev/null 2>&1; then
            echo "Detected existing SynapseCode managed by dpkg/apt in /usr."
            echo "To update in-place without duplicating installations, install the new .deb package:"
            echo "  sudo apt install ./synapsecode_${PACKAGE_VERSION}_amd64.deb"
            echo "Or pass --user / --prefix <dir> to install a separate copy."
            exit 0
        fi
        PREFIX="${EXISTING_PREFIX}"
    fi
fi

if [[ -z "${PREFIX}" ]]; then
    if [[ "${MODE}" == "system" ]] || [[ "${MODE}" == "auto" && "$(id -u)" -eq 0 ]]; then
        PREFIX="/usr/local"
    else
        PREFIX="${HOME}/.local"
    fi
fi

BIN_DIR="${PREFIX}/bin"
DATA_DIR="${PREFIX}/share/synapsecode"
APP_DIR="${PREFIX}/share/applications"
ICON_DIR="${PREFIX}/share/icons/hicolor/scalable/apps"

IS_UPDATE=0
INSTALLED_VERSION=""
if [[ -x "${BIN_DIR}/synapsecode" ]]; then
    IS_UPDATE=1
    if [[ -f "${DATA_DIR}/VERSION" ]]; then
        INSTALLED_VERSION="$(tr -d '[:space:]' < "${DATA_DIR}/VERSION")"
    else
        INSTALLED_VERSION="unknown"
    fi
fi

if [[ "${CHECK_ONLY}" -eq 1 ]]; then
    if [[ "${IS_UPDATE}" -eq 1 ]]; then
        echo "Detected SynapseCode ${INSTALLED_VERSION} at ${PREFIX} (package version: ${PACKAGE_VERSION})"
    else
        echo "No existing SynapseCode installation found at ${PREFIX} (package version: ${PACKAGE_VERSION})"
    fi
    exit 0
fi

if [[ "${IS_UPDATE}" -eq 1 ]]; then
    if [[ "${INSTALLED_VERSION}" == "${PACKAGE_VERSION}" && "${PACKAGE_VERSION}" != "unknown" && "${FORCE}" -eq 0 ]]; then
        echo "SynapseCode ${PACKAGE_VERSION} is already installed and up to date at ${PREFIX}."
        echo "Re-run with --force to refresh installed files."
        exit 0
    fi
    echo "Detected existing SynapseCode (${INSTALLED_VERSION}) at ${PREFIX}. Updating in-place to ${PACKAGE_VERSION}..."
else
    echo "Installing SynapseCode ${PACKAGE_VERSION} to ${PREFIX}..."
fi

if [[ ! -w "${PREFIX}" && ! -w "$(dirname "${PREFIX}")" && "$(id -u)" -ne 0 ]]; then
    echo "Permission denied writing to ${PREFIX}. Re-run with sudo or specify --user / --prefix <dir>." >&2
    exit 1
fi

SRC_DESKTOP="${SCRIPT_DIR}/share/applications/synapsecode.desktop"
if [[ ! -f "${SRC_DESKTOP}" && -f "${SCRIPT_DIR}/synapsecode.desktop" ]]; then
    SRC_DESKTOP="${SCRIPT_DIR}/synapsecode.desktop"
fi

SRC_ICON="${SCRIPT_DIR}/share/icons/hicolor/scalable/apps/synapsecode.svg"
if [[ ! -f "${SRC_ICON}" && -f "${SCRIPT_DIR}/synapsecode.svg" ]]; then
    SRC_ICON="${SCRIPT_DIR}/synapsecode.svg"
fi

mkdir -p "${BIN_DIR}" "${DATA_DIR}/resources" "${APP_DIR}" "${ICON_DIR}"

install_atomic() {
    local src="$1"
    local dst="$2"
    local tmp="${dst}.new.$$"
    install -m 0755 "${src}" "${tmp}"
    mv -f "${tmp}" "${dst}"
}

install_atomic "${SRC_BIN}/synapsecode" "${BIN_DIR}/synapsecode"
install_atomic "${SRC_BIN}/synapse-cli" "${BIN_DIR}/synapse-cli"

rm -rf "${DATA_DIR}/resources.new.$$"
mkdir -p "${DATA_DIR}/resources.new.$$"
cp -a "${SRC_RES}/." "${DATA_DIR}/resources.new.$$/"
rm -rf "${DATA_DIR}/resources"
mv "${DATA_DIR}/resources.new.$$" "${DATA_DIR}/resources"

printf '%s\n' "${PACKAGE_VERSION}" > "${DATA_DIR}/VERSION"

if [[ -f "${SRC_DESKTOP}" ]]; then
    sed "s|^Exec=synapsecode|Exec=${BIN_DIR}/synapsecode|" "${SRC_DESKTOP}" > "${APP_DIR}/synapsecode.desktop"
    chmod 0644 "${APP_DIR}/synapsecode.desktop"
fi

if [[ -f "${SRC_ICON}" ]]; then
    install -m 0644 "${SRC_ICON}" "${ICON_DIR}/synapsecode.svg"
fi

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "${APP_DIR}" >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "${PREFIX}/share/icons/hicolor" >/dev/null 2>&1 || true
fi

if [[ "${IS_UPDATE}" -eq 1 ]]; then
    echo "SynapseCode updated in-place (${INSTALLED_VERSION} -> ${PACKAGE_VERSION}) at ${PREFIX}"
else
    echo "SynapseCode ${PACKAGE_VERSION} installed to ${PREFIX}"
fi
echo "  GUI: ${BIN_DIR}/synapsecode"
echo "  CLI: ${BIN_DIR}/synapse-cli"
if [[ ":${PATH}:" != *":${BIN_DIR}:"* ]]; then
    echo "Add ${BIN_DIR} to your PATH to invoke synapsecode and synapse-cli directly."
fi

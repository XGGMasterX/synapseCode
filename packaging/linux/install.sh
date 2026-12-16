#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODE="auto"
PREFIX=""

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
        -h|--help)
            echo "Usage: $0 [--user | --system | --prefix <dir>]"
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

if [[ -z "$PREFIX" ]]; then
    if [[ "$MODE" == "system" ]] || [[ "$MODE" == "auto" && "$(id -u)" -eq 0 ]]; then
        PREFIX="/usr/local"
    else
        PREFIX="${HOME}/.local"
    fi
fi

BIN_DIR="${PREFIX}/bin"
DATA_DIR="${PREFIX}/share/synapsecode"
APP_DIR="${PREFIX}/share/applications"
ICON_DIR="${PREFIX}/share/icons/hicolor/scalable/apps"

SRC_BIN="${SCRIPT_DIR}/bin"
if [[ ! -f "${SRC_BIN}/synapsecode" && -f "${SCRIPT_DIR}/synapsecode" ]]; then
    SRC_BIN="${SCRIPT_DIR}"
fi

SRC_RES="${SCRIPT_DIR}/share/synapsecode/resources"
if [[ ! -d "${SRC_RES}" && -d "${SCRIPT_DIR}/resources" ]]; then
    SRC_RES="${SCRIPT_DIR}/resources"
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

install -m 0755 "${SRC_BIN}/synapsecode" "${BIN_DIR}/synapsecode"
install -m 0755 "${SRC_BIN}/synapse-cli" "${BIN_DIR}/synapse-cli"
cp -a "${SRC_RES}/." "${DATA_DIR}/resources/"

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

echo "SynapseCode installed to ${PREFIX}"
echo "  GUI: ${BIN_DIR}/synapsecode"
echo "  CLI: ${BIN_DIR}/synapse-cli"
if [[ ":${PATH}:" != *":${BIN_DIR}:"* ]]; then
    echo "Add ${BIN_DIR} to your PATH to invoke synapsecode and synapse-cli directly."
fi

#!/usr/bin/env bash
set -euo pipefail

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

rm -f "${PREFIX}/bin/synapsecode"
rm -f "${PREFIX}/bin/synapse-cli"
rm -rf "${PREFIX}/share/synapsecode"
rm -f "${PREFIX}/share/applications/synapsecode.desktop"
rm -f "${PREFIX}/share/icons/hicolor/scalable/apps/synapsecode.svg"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "${PREFIX}/share/applications" >/dev/null 2>&1 || true
fi

echo "SynapseCode removed from ${PREFIX}"

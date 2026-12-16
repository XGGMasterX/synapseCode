#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${1:-0.0.1}"
BUILD_DIR="${2:-${ROOT_DIR}/cmake-build-release}"
OUT_DIR="${3:-${ROOT_DIR}/out/installers}"
JOBS="${SYNAPSE_BUILD_JOBS:-4}"

VERSION="${VERSION#v}"
ARCH="$(uname -m)"

mkdir -p "${OUT_DIR}"

CMAKE_EXTRA_ARGS=()
if [[ -d "${ROOT_DIR}/build/_deps/nlohmann_json-src" ]]; then
    CMAKE_EXTRA_ARGS+=("-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=${ROOT_DIR}/build/_deps/nlohmann_json-src")
fi
if [[ -d "${ROOT_DIR}/build/_deps/imgui-src" ]]; then
    CMAKE_EXTRA_ARGS+=("-DFETCHCONTENT_SOURCE_DIR_IMGUI=${ROOT_DIR}/build/_deps/imgui-src")
fi

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DSYNAPSE_BUILD_TESTS=OFF \
    -DSYNAPSE_PACKAGE_VERSION="${VERSION}" \
    "${CMAKE_EXTRA_ARGS[@]}"

nice -n 10 cmake --build "${BUILD_DIR}" --parallel "${JOBS}"

cpack --config "${BUILD_DIR}/CPackConfig.cmake" -B "${OUT_DIR}" -G "DEB;STGZ"

STAGE_DIR="${OUT_DIR}/stage-linux"
rm -rf "${STAGE_DIR}"
BUNDLE_NAME="SynapseCode-${VERSION}-linux-${ARCH}-portable"
mkdir -p "${STAGE_DIR}/${BUNDLE_NAME}/bin" \
         "${STAGE_DIR}/${BUNDLE_NAME}/share/synapsecode/resources" \
         "${STAGE_DIR}/${BUNDLE_NAME}/share/applications" \
         "${STAGE_DIR}/${BUNDLE_NAME}/share/icons/hicolor/scalable/apps"

cp "${BUILD_DIR}/synapsecode" "${BUILD_DIR}/synapse-cli" "${STAGE_DIR}/${BUNDLE_NAME}/bin/"
cp "${BUILD_DIR}/VERSION" "${STAGE_DIR}/${BUNDLE_NAME}/share/synapsecode/VERSION"
cp -a "${ROOT_DIR}/resources/." "${STAGE_DIR}/${BUNDLE_NAME}/share/synapsecode/resources/"
cp "${ROOT_DIR}/packaging/linux/synapsecode.desktop" "${STAGE_DIR}/${BUNDLE_NAME}/share/applications/"
cp "${ROOT_DIR}/packaging/assets/synapsecode.svg" "${STAGE_DIR}/${BUNDLE_NAME}/share/icons/hicolor/scalable/apps/"
cp "${ROOT_DIR}/packaging/linux/install.sh" "${ROOT_DIR}/packaging/linux/uninstall.sh" "${ROOT_DIR}/README.md" "${STAGE_DIR}/${BUNDLE_NAME}/"
chmod +x "${STAGE_DIR}/${BUNDLE_NAME}/install.sh" "${STAGE_DIR}/${BUNDLE_NAME}/uninstall.sh"

tar -C "${STAGE_DIR}" -czf "${OUT_DIR}/${BUNDLE_NAME}.tar.gz" "${BUNDLE_NAME}"
rm -rf "${STAGE_DIR}" "${OUT_DIR}/_CPack_Packages"

for f in "${OUT_DIR}"/SynapseCode-*.sh; do
    if [[ -f "$f" ]]; then
        chmod +x "$f"
    fi
done

echo "Generated Linux installers in ${OUT_DIR}:"
ls -lh "${OUT_DIR}"

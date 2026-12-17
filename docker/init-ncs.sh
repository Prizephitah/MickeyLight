#!/usr/bin/env bash
set -euo pipefail

NCS_DIR="/opt/ncs"
VENV_DIR="${NCS_DIR}/.venv"
SDK_DIR="${NCS_DIR}/zephyr-sdk"
ZIGBEE_REV="${NCS_ZIGBEE_REV:-v2.0.0}"

if [ ! -d "${VENV_DIR}" ]; then
    echo "Creating persistent Python venv in ${VENV_DIR}..."
    python3 -m venv "${VENV_DIR}"
fi
# Ensure persistent venv is active for west and pip installs
export VIRTUAL_ENV="${VENV_DIR}"
export PATH="${VENV_DIR}/bin:${PATH}"
pip install --no-cache-dir --upgrade pip west

if [ ! -d "${NCS_DIR}/.west" ]; then
    echo "Initializing ncs-zigbee (${ZIGBEE_REV}) workspace in ${NCS_DIR}..."
    west init -m https://github.com/nrfconnect/ncs-zigbee --mr "${ZIGBEE_REV}" "${NCS_DIR}"
fi

cd "${NCS_DIR}"
echo "Updating west modules (shallow fetch)..."
west update --narrow -o=--depth=1

echo "Exporting Zephyr CMake package..."
west zephyr-export

echo "Installing Zephyr / nRF Python dependencies..."
if west packages pip --help >/dev/null 2>&1; then
    west packages pip --install
else
    for req in \
        "${NCS_DIR}/zephyr/scripts/requirements.txt" \
        "${NCS_DIR}/zephyr/scripts/requirements-base.txt" \
        "${NCS_DIR}/nrf/scripts/requirements.txt" \
        "${NCS_DIR}/nrf/scripts/requirements-base.txt" \
        "${NCS_DIR}/bootloader/mcuboot/scripts/requirements.txt"; do
        if [ -f "${req}" ]; then
            pip install --no-cache-dir -r "${req}"
        fi
    done
fi

if [ ! -d "${SDK_DIR}" ]; then
    echo "Installing Zephyr SDK (arm-zephyr-eabi + host tools) into ${SDK_DIR}..."
    cd "${NCS_DIR}/zephyr"
    west sdk install -d "${SDK_DIR}" --toolchains arm-zephyr-eabi
fi

echo "NCS + Zigbee container workspace ready."

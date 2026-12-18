#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-2-Clause-Patent
# Run from a Linux checkout with EDK II dependencies and BaseTools installed.
set -e
cd "$(dirname "$0")"
case "$1" in
  RV64) arch=RISCV64; platform=OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc
        tree=RiscVVirtQemu; code=RISCV_VIRT_CODE; vars=RISCV_VIRT_VARS; size=32M ;;
  ARM64) arch=AARCH64; platform=ArmVirtPkg/ArmVirtQemu.dsc
         tree=ArmVirtQemu-AArch64; code=QEMU_EFI; vars=QEMU_VARS; size=64M ;;
  *) echo 'Usage: bash build-virt.sh RV64|ARM64' >&2; exit 2 ;;
esac
target=$1
source edksetup.sh BaseTools
python3 MoeRainPkg/Tools/GenModernLogo.py
build -a "$arch" -t CLANGDWARF -b RELEASE -p "$platform" -D MOERAIN_VIRT=TRUE -n "${JOBS:-8}"
fv=Build/$tree/RELEASE_CLANGDWARF/FV
out=Build/MoeRainModern/$target
mkdir -p "$out"
cp "$fv/$code.fd" "$out/OVMF_CODE.fd"
cp "$fv/$vars.fd" "$out/OVMF_VARS.fd"
# QEMU virt exposes two equal-sized pflash banks, larger than the EDK II FDs.
truncate -s "$size" "$out/OVMF_CODE.fd" "$out/OVMF_VARS.fd"
echo "Firmware: $out"

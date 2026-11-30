#!/bin/sh
# Copyright (c) 2026 Natalia Portillo <claunia@claunia.com>
# SPDX-License-Identifier: GPL-2.0-or-later
# Mac OS X 10.3.9 on a Power Mac G4 (mac99): G4, 1 GB RAM, an ATI Radeon
# 9200 (rv280) on the PCI bus with Apple's own ATI drivers, Sun GEM
# Ethernet.
#
# ROM=file.rom gives the card the ROM of an Apple ATI card (an Open
# Firmware FCode image, such as the Radeon 9200 Mac Edition's): the patched
# OpenBIOS runs its FCode as a Mac does, and Mac OS X gets the card as on a
# Mac, with all the resolutions and depths of the monitor. MODEL= picks
# the radeon model that goes with that ROM (rv280 by default; rv250d for a
# Radeon 9000, r200 for an 8500, rv200 for a 7500, rv100 for a 7000).
# Without ROM the firmware makes Apple's nodes itself; the ATI drivers
# attach, but only in the mode of the firmware's console (-g).
# Q= picks the QEMU binary.
cd "$(dirname "$0")" || exit 1
if [ -z "$Q" ]; then
    case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) Q=bin/macos-arm64/qemu-system-ppc ;;
    Linux-x86_64) Q=bin/linux-x86_64/qemu-system-ppc ;;
    Linux-aarch64) Q=bin/linux-aarch64/qemu-system-ppc ;;
    *) echo "No QEMU binary for $(uname -sm)" >&2; exit 1 ;;
    esac
fi
# SDL on macOS drops the click that focuses a window
export SDL_MOUSE_FOCUS_CLICKTHROUGH=1
# The terminal holds the QEMU monitor.
exec "$Q" \
 -name "Mac OS X 10.3.9 G4 MAC99" \
 -M mac99 -m 1G \
 -bios openbios-ppc-radeon \
 -g 1024x768x32 \
 -vga none \
 -device radeon,model=${MODEL:-rv280},vgamem_mb=64${ROM:+,romfile=$ROM} \
 -netdev user,id=n0 -device sungem,netdev=n0 \
 -drive file=macosx_10.3.9.qcow2,if=ide,index=0,format=qcow2 \
 -monitor stdio \
 "$@"

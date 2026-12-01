#!/bin/sh
# Copyright (c) 2026 Natalia Portillo <claunia@claunia.com>
# SPDX-License-Identifier: GPL-2.0-or-later
# Mac OS X 10.3.9 on a Power Mac G4 (AGP Graphics) (mac99): G4, 1 GB RAM,
# the ATI Rage 128 Pro of mac99 in its AGP slot with Apple's own Rage 128
# drivers (ATIRage128.kext and the ATY,Rage128 ndrv), Sun GEM Ethernet.
#
# The card runs the Open Firmware FCode of the ROM of Apple's card
# (pc-bios/ati-mac-rage128p.rom), as on a Mac.
#
# MODEL= gives a Radeon instead, LEMU's radeon device with that model
# (rv100, rv200, r200, rv250d, rv280, rv280b, r100), also in the AGP slot
# and with the ROM of ATI's Mac card of that model. ROM=file.rom gives the
# card another ROM (an Open Firmware FCode image). Q= picks the QEMU
# binary.
cd "$(dirname "$0")" || exit 1
if [ -z "$Q" ]; then
    case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) Q=bin/macos-arm64/qemu-system-ppc ;;
    Linux-x86_64) Q=bin/linux-x86_64/qemu-system-ppc ;;
    Linux-aarch64) Q=bin/linux-aarch64/qemu-system-ppc ;;
    *) echo "No QEMU binary for $(uname -sm)" >&2; exit 1 ;;
    esac
fi
if [ -n "$MODEL" ]; then
    set -- -vga none -device radeon,model=$MODEL,vgamem_mb=64${ROM:+,romfile=$ROM} "$@"
elif [ -n "$ROM" ]; then
    set -- -vga none -device ati-vga,romfile=$ROM "$@"
fi
# SDL on macOS drops the click that focuses a window
export SDL_MOUSE_FOCUS_CLICKTHROUGH=1
# The terminal holds the QEMU monitor.
exec "$Q" \
 -name "Mac OS X 10.3.9 G4 MAC99" \
 -M mac99 -m 1G \
 -g 1024x768x32 \
 -netdev user,id=n0 -device sungem,netdev=n0 \
 -drive file=macosx_10.3.9.qcow2,if=ide,index=0,format=qcow2 \
 -monitor stdio \
 "$@"

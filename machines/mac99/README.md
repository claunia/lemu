# Mac OS X on the Power Mac G4 (mac99) with an ATI Radeon

<!-- Copyright (c) 2026 Natalia Portillo <claunia@claunia.com> -->

**TL;DR** [macosx1039/run.sh](macosx1039/run.sh) boots Mac OS X 10.3.9 on
`-M mac99` with LEMU's `radeon` device as a Radeon 9200 and Apple's own ATI
drivers: `ATIRadeon8500.kext` (the 2D accelerator), the ATI `ndrv` and the
ATI OpenGL renderer. It needs `pc-bios/openbios-ppc-radeon`, an OpenBIOS
that runs the Open Firmware FCode of the card's ROM as a Mac does.

## Running it

    ROM=roms/ati_ret_9200_201_pciagp_full.rom ./run.sh

in a folder with `macosx_10.3.9.qcow2` (and the ROM). `Q=` picks the QEMU
binary, `MODEL=` the radeon model that goes with the ROM:

| ROM (Apple's ATI card) | `MODEL=` | Nodes the FCode makes |
|---|---|---|
| Radeon 9200 Mac Edition (retail) | `rv280` (5960) | `ATY,BugsyParent`, `ATY,Bugsy_A`, `_B` |
| Radeon 9200 (OEM) | `rv280b` (5961) | `ATY,BelcheriParent` |
| Radeon 9000 Pro (OEM) | `rv250d` (4966) | `ATY,PheonixParent` |
| Radeon 9000 Pro (retail) | `rv250d` (4966) | `ATY,Radeon9000iParent` |
| Radeon 8500 Mac Edition | `r200` (514c) | `ATY,R200Parent`, `ATY,R200i_A`, `_B` |
| Radeon 7500 (G4 OEM) | `rv200` (5157) | `ATY,BlueStoneParent` |
| Radeon 7000 Mac Edition | `rv100` (5159) | `ATY,RV100Parent`, `ATY,RV100ad_A`, `_B` |
| Radeon 7200 (PCI) | `5144` | `ATY,RADEONp` (one head) |

The FCode of every ROM above runs and makes its nodes; Mac OS X was booted
to the desktop with the Radeon 9200 retail and the Radeon 8500 ROMs.
The ROM must be an Open Firmware image (PCI code type 1), as the ROMs of
Apple's ATI cards are. With one, Mac OS X sees the card as on a Mac: the
FCode reads the monitor's EDID, sets 1280x800, puts its `ndrv` in
`driver,AAPL,MacOS,PowerPC`, and System Preferences offers every mode and
depth of the monitor.

Without `ROM=` the card has QEMU's PC BIOS, which has no FCode. The
firmware then makes the nodes and `ATY,*` properties of Apple's FCode
itself (with the EDID it reads through DDC) and a console in the mode of
`-g`. The ATI `ndrv` on the disk and `ATIRadeon8500.kext` attach, but the
`ndrv` stays in that boot mode: Displays lists only it.

## What works (Radeon 9200 ROM)

- OpenBIOS console, BootX and the verbose boot on the card at 1280x800.
- The desktop through `IOATINDRV` (`.Display_DualHead`) on
  `ATY,Bugsy_A@0`, with `ATIRadeon8500` and its `ATIR2002DContext` and
  `ATIR200Surface` under `ATY,BugsyParent@F`; `kextstat` shows
  `com.apple.ATIRadeon8500` and `com.apple.driver.ndrv.ATY,Bugsy`.
- Resolution and depth changes in System Preferences (1024x768, thousands
  and millions of colours tried).
- System Profiler: `ATY,RV280`, 64 MB, ROM 113-A27503-201, display
  "QEMU Monitor" 1280x800 32-bit, `ATY,Bugsy_B` with no display.
- OpenGL: CGL lists ATI's hardware renderer 0x21601 (accelerated, 64 MB).
  Quartz Extreme is off (`CGDisplayUsesOpenGLAcceleration` 0): Mac OS X
  10.3 gives it to AGP cards only, and the card is on the PCI bus.

## Firmware

[firmware/build.sh](firmware/build.sh) builds `pc-bios/openbios-ppc-radeon`
in Docker ([firmware/Dockerfile](firmware/Dockerfile), the fcode-utils
image of `roms/openbios/docker`) from `roms/openbios` and
[firmware/openbios-radeon.patch](firmware/openbios-radeon.patch):

- the Radeons of the R100 and R200 families in the PCI database; their
  callback runs the FCode image of the PCI ROM with `byte-load`, or makes
  Apple's nodes when there is none;
- `map-in`, `map-out` and `config-b@` ... `config-l!` on the PCI bus nodes,
  which plug-in FCode calls (`map-in` takes the address from
  `assigned-addresses`, as Apple's FCode passes it, or an offset in the
  BAR);
- `rb@` ... `rl!` that swap the bytes of PCI registers, as on a Mac (they
  were stubs);
- `fb8-install` takes the mode of the card's FCode from its node's
  `width`, `height`, `depth` and `linebytes`;
- the main PCI bus of mac99 has 512 MB from 0x80000000, room for the
  Radeon's 128 MB aperture with its registers and ROM after it.

## QEMU changes

- `hw/pci-host/uninorth.c`: the main PCI bus has 512 MB from 0x80000000
  (and says so in register 0x48 for Mac OS X's AppleMacRiscPCI), as the
  firmware above expects. The AGP bus still has no memory window, so the
  card stays on the main PCI bus.
- `hw/display/radeon.c`: aperture 1, the second half of the linear
  aperture, shows the video memory too (Apple's FCode and Mac OS X put the
  frame buffer there), with the tiled surfaces on both; on the R200 family
  the tile mode of `SURFACE*_INFO` has R200's meaning (1 macro, 2 micro, 3
  both).
- `hw/display/radeon_2d.c`: the 2D engine starts left to right, top to
  bottom; ATI's Mac OS X driver never writes `DP_CNTL`.
- `hw/ppc/Kconfig`: `MAC_NEWWORLD` implies `RADEON`.

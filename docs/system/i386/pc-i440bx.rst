.. Copyright (c) 2026 Natalia Portillo <claunia@claunia.com>

i440BX AGPset PC (``pc-i440bx``, ``bx``)
========================================

``pc-i440bx`` is a PC of 1998 to 2000 with Intel's 440BX AGPset, such as
an Asus P2B or an Abit BX6, and a real AGP slot. It is the i440FX PC
(``pc``) with the 440BX's host bridge and AGP port:

* the 82443BX host bridge (8086:7190) at 00:00.0. It has the PAM and SMRAM
  registers of the i440FX, NBXCFG, the DRAM row boundaries, an AGP 1.0
  capability (1x and 2x, side band addressing) and the AGP aperture:
  APBASE (BAR0), APSIZE, AGPCTRL and ATTBASE;
* the 82443BX PCI-to-AGP bridge (8086:7191) at 00:01.0. Its secondary bus,
  ``agp.0``, is the AGP slot. The default VGA goes there, as an AGP card
  when it is one (``-vga radeon`` gets ``agp=on``);
* the PIIX4 (82371AB: 8086:7110, 7111, 7112, 7113) at 00:07.0 to 00:07.3,
  with its USB controller;
* a Pentium III (``-cpu pentium3``) unless ``-cpu`` says otherwise.

The AGP aperture
~~~~~~~~~~~~~~~~

The aperture is a prefetchable memory BAR of the host bridge. Its pages
are those of the graphics aperture translation table (GATT): one 32-bit
entry for each 4 KiB page of the aperture, at ATTBASE in RAM, each with
the address of a page of RAM. The CPUs and the bus masters (a card in the
AGP slot that fetches through its ``AGP_BASE``) both reach the pages the
table names.

The chip keeps the entries it has used in its GTLB until software clears
and sets AGPCTRL bit 7, as Linux's agpgart does after it changes the
table. The machine drops the translations the CPUs have cached on any
write to the AGP registers.

APSIZE is the aperture size the BIOS chose. It is read-only here; the
size is that of the ``aperture-size`` property of the host bridge, a
power of two from 4 MiB to 256 MiB, 64 MiB by default::

    -global i440BX.aperture-size=128M

An AGP card
~~~~~~~~~~~

``radeon`` with ``agp=on`` has an AGP capability. Put it in the AGP
slot::

    qemu-system-i386 -M pc-i440bx -vga none \
        -device radeon,model=r200,agp=on,bus=agp.0 ...

Firmware
~~~~~~~~

The machine starts ``bios-i440bx.bin``: SeaBIOS with a patch that knows
the 82443BX (shadow RAM, SMM, the ``$PIR`` table with the PIIX4 router at
00:07.0 and the AGP slot, an MP table with the buses behind bridges, and
MTRRs as a BX board's BIOS sets them: uncached by default, write-back
RAM, so that drivers can make the aperture and the frame buffer
write-combining; ATI's fglrx gives up without that). The patch and its build
script are in ``machines/pc-i440bx/firmware``.

The ACPI tables are the i440FX's, with the PIIX4's ISA bridge and power
management where this machine has them. There is no ACPI PCI hotplug
behind the AGP bridge.

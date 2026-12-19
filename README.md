# Emu68BootMenu

A fullscreen 68k Intuition boot manager for AmigaOS. Install it in `C:` on the boot partition and launch it before Workbench. Copy `Emu68BootMenu.conf.example` to `S:Emu68BootMenu.conf` and edit the device names and labels.

```
DH0: Main Workbench
SD1: Rescue system
default DH0:
timeout 10
```

Configured entries appear first. The menu then lists other mounted, bootable disks by volume and device name. It skips its own system disk unless explicitly listed.

Use Up, Down and Return or click an entry. Escape continues startup. The first entry is the default unless specified. The timeout is in seconds. Zero disables it.

Choosing the current disk continues startup. Choosing another bootable partition restarts and selects it for one boot. Saved partition priorities stay unchanged.

For a separate loader, add these lines after the disk entry. The optional `args` line passes arguments directly to the program. Its current directory is the selected disk. `SYS:` still points to the boot partition.

```
loader SD1: BootMenu:C/Emu68BootOS4
args SD1: --boot BootMenu:KickLayout-PC
```

Build with `amigadev/crosstools:m68k-amigaos`.

```sh
cmake -S . -B build -DM68K_CRT=custom -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel --target install
```

Licensed under MPL-2.0.

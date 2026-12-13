# Emu68BootMenu

A fullscreen 68k Intuition menu for choosing AmigaOS 3.2.3 or 4.1 Final Edition before Workbench starts.

Use Up, Down and Return or click an entry. Escape or a ten-second timeout selects 3.2.3. Moving the selection cancels the timeout.

Install in `C:`. The menu prints `3` or `4` for the calling AmigaDOS script. It requires DOS and leaves OS loading to the caller.

```
Set system `C:Emu68BootMenu`
Echo $system
```

Build with `amigadev/crosstools:m68k-amigaos`.

```sh
cmake -S . -B build -DM68K_CRT=custom -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel --target install
```

Licensed under MPL-2.0.

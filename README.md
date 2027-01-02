<p align="center">
  <img src=".github/assets/banner.png" width="100%" alt="Gauntlet: Dark Legacy decompilation for the Nintendo GameCube. Turning machine code back into C source.">
</p>

# Gauntlet: Dark Legacy decompilation

This project rebuilds the source code of **Gauntlet: Dark Legacy** for the Nintendo GameCube.
The goal is C and C++ code that a person could have written, and that compiles to exactly the same
machine code as the original game.

It is a fork of [sabishii-bit's decompilation](https://github.com/sabishii-bit/Gauntlet-Dark-Legacy-Decompilation),
which did the groundwork and most of the matching. This fork carries on from there, one function at a time.

## Progress

<!-- progress:begin -->
<img src=".github/assets/progress.svg" width="100%" alt="Progress: 2,806 of 2,990 functions match the original game. The numbers are in the table below.">

| | Start of this fork | Now |
| --- | ---: | ---: |
| Functions that match exactly | 2,681 of 2,990 | **2,806 of 2,990** |
| Matching code, by size | 63.8% | **75.3%** |
| Finished files, built from C/C++ | 213 of 399 | **237 of 399** |
| Code in finished files | 30.8% | **44.5%** |
| Matching data | 10.9% | **19.0%** |
<!-- progress:end -->

"Matches" means that the compiler produces the same instructions as in the original game. A file is
finished when all of its code and data match, and the game is then built from that source. For the
other files the build still uses pieces taken from your own copy of the game.

After a full build, `python tools/progress_card.py` updates the picture and the table.

## What is being done

**Finished since this fork started**

| Part | Files |
| --- | --- |
| Bosses | `boss.c`, `bosscam.c` |
| Animation | `action.c`, `atree.c` |
| Graphics and text | `auxanim.c`, `mb_font.c`, `mb_model.c`, `pb_error.c`, `pb_window.c` |
| World and camera | `newcam.c`, `worldcol.c`, `btricol.c` |
| Shop and menus | `shop.c`, `auxscreen.c`, `message.c` |
| Sound and system | `dcs.c`, `fakelib.c`, `vsprintf.c`, `gamemain.c` |

**Next**

- Match the functions that are left. Most of them are already very close, and the last few
  instructions are the hard part.
- Finish more files, so that more of the game is built from source.
- Match more of the data.

Every change is tested before it goes online: the built game file must stay identical, and no
function may get worse.

## About this repository

It is built with [decomp-toolkit](https://github.com/encounter/decomp-toolkit) and the
[dtk-template](https://github.com/encounter/dtk-template) project structure.

This repository does **not** contain any game assets or assembly whatsoever. An existing copy of the game is required.

The required original `main.dol` input is:

| Version    | Game ID  | SHA-1                                      |
| ---------- | -------- | ------------------------------------------ |
| Rev 1 (USA) | `GUNE5D` | `7cba77aa496eb0fc5ffec60efd9680aa9635d679` |

Dependencies
============

Windows
--------

On Windows, it's **highly recommended** to use native tooling. WSL or msys2 are **not** required.  
When running under WSL, [objdiff](#diffing) is unable to get filesystem notifications for automatic rebuilds.

- Install [Python](https://www.python.org/downloads/) and add it to `%PATH%`.
- Download [ninja](https://github.com/ninja-build/ninja/releases) and add it to `%PATH%`.
  - Quick install via pip: `pip install ninja`

macOS / Linux
--------------

- Install [ninja](https://github.com/ninja-build/ninja/wiki/Pre-built-Ninja-packages).

[wibo](https://github.com/decompals/wibo), a minimal 32-bit Windows binary wrapper, will be automatically downloaded and used to run the CodeWarrior compilers.

All other tools (compilers, objdiff-cli, sjiswrap, etc.) are downloaded automatically during the build.

The optional, locally derived `GC/1.2.5s` and `GC/1.2.5sn` matching profiles
are not distributed in the compiler archive. Their open, hash-pinned setup is
documented in [tools/gdl/mwcc_p6/README.md](tools/gdl/mwcc_p6/README.md).

Building
========

- Clone the repository:

  ```sh
  git clone https://github.com/AreallyBadSN/Gauntlet-Dark-Legacy-Decompilation.git
  ```

- Copy your game's disc image into `orig/GUNE5D/`.
  - Supported formats: ISO (GCM), RVZ, WIA, WBFS, CISO, NFS, GCZ, TGC
  - Alternatively, place extracted files directly (e.g. `orig/GUNE5D/sys/main.dol`).
  - After the initial build, the disc image can be deleted to save space (objects are extracted to the filesystem).

- Configure:

  ```sh
  python configure.py
  ```

- Build:

  ```sh
  ninja
  ```

The build is verified against [config/GUNE5D/build.sha1](config/GUNE5D/build.sha1),
which targets the extab-cleaned reference, not the original input hash above.

`ExceptionPPC.cpp` links from stock GC 1.2.5 output without postprocessing.
Its runtime header retains a user-approved `NMWEXCEPTION_CPP` compatibility
split between inline and out-of-line exception methods; this has a strict
C++ one-definition-rule caveat, documented in [AGENTS.md](AGENTS.md).
`NMWException.cpp` itself still uses an extracted fallback object.

Diffing
=======

Once the initial build succeeds, an `objdiff.json` should exist in the project root.

Download the latest release from [encounter/objdiff](https://github.com/encounter/objdiff). Under project settings, set `Project directory`. The configuration should be loaded automatically.

Select an object from the left sidebar to begin diffing. Changes to the project will rebuild automatically: changes to source files, headers, `configure.py`, `splits.txt` or `symbols.txt`.

Xbox debug symbols
==================

[research/xbox_symbols/](research/xbox_symbols/) contains ~3,500 type definitions (structs, enums,
unions — with exact field offsets and sizes) extracted from leaked PDB debug symbols of the **Xbox**
version of the game. Because Midway shared the game codebase across platforms, these layouts carry
over to the GameCube binary.

> [!NOTE]
> **Verified:** decompiling `AtreeFindNode`/`AtreeMatch` in the GUNE5D DOL shows every field offset,
> struct size, and array stride matching the PDB definitions of `atree`, `anode`, `anodeinfo`,
> `atreelist`, and `atreeinfo` exactly (11/11 offsets checked — e.g. `atree.nanodes` @ 0x3C,
> `sizeof(anode)` = 0x28, `atreeinfo.offset` @ 0x20).

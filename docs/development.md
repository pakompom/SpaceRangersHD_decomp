# Development

## Setup

Python 3.11+, Rust 1.90+, Clang, 7-Zip and innoextract are required.
Linux needs Wine with 32-bit support; macOS setup downloads a pinned Wine build,
and Apple Silicon needs Rosetta 2.

Ubuntu 24.04 (x86-64):

```sh
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install --no-install-recommends build-essential clang python3 python3-venv p7zip-full wine wine32:i386 xvfb xauth innoextract
```

macOS, with Homebrew and the command-line developer tools:

```sh
brew install python rust sevenzip innoextract
```

Clone with `--recurse-submodules`, or initialize an existing checkout, then prepare
the compiler:

```sh
git submodule update --init
python3 setup/setup.py
```

Setup downloads the inputs pinned in `setup/inputs.json`, prepares Delphi and
builds pasmatch. Project downloads and build outputs go under `.local/`; Rust
build output goes under `pasmatch/target/`.

The pasmatch launcher uses `.local/wine/` when present, or `WINE=/path/to/wine` to select an
existing installation, with a project-specific `.local/wineprefix`.
`python3 setup/setup.py --compiler-dir PATH` accepts a directory containing the
pinned Delphi 2007 executables.

## Shared toolchain

[pasmatch](https://github.com/pakompom/pasmatch) is pinned in the `pasmatch/`
submodule. Run `git submodule update --init` after changing project revisions.
For local toolchain development, set `PASMATCH_HOME` to a separate checkout;
`PASMATCH_BIN` can select an already-built CLI. See the
[pasmatch development guide](https://github.com/pakompom/pasmatch/blob/main/docs/development.md) for dependency updates and Rust checks.

## Build and match

```sh
./pasmatch/pasmatch check
./pasmatch/pasmatch verify
```

`check` validates declarations and recovered bodies. `verify` builds
`.local/build/layout/Rangers.exe`, checks the complete file against `project.toml`,
and records `.local/verification.json`. It also compares with `game/Rangers.exe`
when present; checksum verification works without a game installation.

For function diagnostics, place the original executable
at `game/Rangers.exe`:

```sh
./pasmatch/pasmatch match --all
./pasmatch/pasmatch match source/quests
./pasmatch/pasmatch match RoutineName
./pasmatch/pasmatch layout
```

`match` reports instruction and reference differences under `.local/match/`,
using a build that retains addressed routines for inspection. `layout` audits
physical placement, resources and library contributions. See the
[matching guide](https://github.com/pakompom/pasmatch/blob/main/docs/matching.md) for report details.

Run compiler commands serially. The compiler worker starts automatically;
stop it with `./pasmatch/pasmatch worker stop` after changing compiler inputs or Wine.
On headless Linux, use `xvfb-run -a ./pasmatch/pasmatch verify`.

## Progress reports

`./pasmatch/pasmatch report` verifies the complete executable and writes
`.local/report.json` in objdiff v2 format. `-o PATH` changes the destination; failed verification removes
the previous report there. Totals cover recovered routine entry chunks, excluding
shared tails, libraries, compiler-generated routines and data. Use `match` to
inspect individual routines and diagnose mismatches.

## Source and compiler

`source/` groups directly compiled Delphi units by subsystem. Field padding,
enum-width directives, declaration order and dependencies stay explicit in Pascal.
`Rangers.dpr` owns the entry point; the unlinked `Rangers.pas` describes symbols
used by matching and IDA. The shared [annotation reference](https://github.com/pakompom/pasmatch/blob/main/docs/declarations.md)
explains native addresses, layouts and routine ownership markers.
Compiler controls in `tests/delphi/` can be built with `./pasmatch/pasmatch compile PATH`.

The November target uses Delphi 2007 **11.0.2963.11001** with optimization enabled.
`aGalaxyStruct` is precompiled so imported set types retain their DCU alignment.
A preliminary build resolves `aItem`'s cyclic interfaces, and the final build reuses
its DCU to preserve default-argument constants in callers. Use a separate checkout
and cache for each release branch.

`setup/inputs.json` pins the December 2007 RAD Studio compiler and resource linker
and the Update 4 libraries. Setup copies the Update 4 DVCLAL resource into the
compiler. Hooks and TSV tables in `setup/delphi/` reproduce physical unit order,
reference-cell order, startup and PACKAGEINFO order, and build timestamps.
Delphi resolves the reference targets and emits their relocations;
`source/Rangers.res` supplies the application icons and version resources.

Two field-only `object` declarations reproduce anonymous-type numbering, while
some arithmetic grouping and control-flow scopes reproduce optimizer output.

## Optional IDA integration

Set `project.database` to the matching IDA database. Batch synchronization uses
IDA with IDAPython: `idat` on PATH, or the executable selected by `IDA`. Close the
database before batch use. The [IDA workflow](https://github.com/pakompom/pasmatch/blob/main/docs/matching.md#ida) covers setup, previewing changes,
conflict handling and saving the database.

### Standalone import (no project toolchain)

Generate a single-file IDA importer from this checkout:

```sh
python3 tools/export_ida.py
```

The exporter needs Python 3.11+, Rust, a C compiler and the initialized pasmatch submodule.
It builds the declaration parser through Cargo and writes
`exports/ida/srhd-2026-11-28.py`. `-o PATH.py` changes the destination. The filename
and target follow `project.toml`. Regenerate after source or adapter edits.

In IDA 9.3+ with IDAPython, open the matching executable, finish auto-analysis,
and choose **File → Script file** (Alt+F7). The importer checks the executable
checksum and original image base before importing declarations. It provides
structures, field notes, routine signatures and names, globals, comments and
call-site annotations. Recorded function boundaries support missing-function
repair. Save the database after completion.

Manual IDA edits produce conflicts. **Use decomp** resolves the reported conflicts
in favor of source declarations. **Cancel** retains the preflight report. In the
IDA console, `srhd_report` shows details, `srhd_sync(apply=False)` previews changes
and `srhd_sync(take_headers=["name:401000"])` resolves an individual key.
Recipients need the generated file and the matching executable in IDA.

## Maintenance

Run the project Python tests with:

```sh
python3 -m unittest discover -s tests -p 'test_*.py'
```

CI initializes pasmatch, prepares Delphi and generates the verified report on
Ubuntu. Shared Rust and adapter checks are documented in the
[pasmatch development guide](https://github.com/pakompom/pasmatch/blob/main/docs/development.md).

# Space Rangers HD: A War Apart - Decompilation

*Космические рейнджеры HD: Революция*

A decompilation project recovering the game's Delphi source code. The recovered
source compiles to a **byte-for-byte identical** `Rangers.exe`.

Both binaries report game version **2.1.2500** (file version `2.1.2500.0`).

| Branch | Build | Distribution | Size (bytes) |
| --- | --- | --- | ---: |
| [`main`](https://github.com/pakompom/SpaceRangersHD_decomp/tree/main) | 2026-11-28 | Universe update | 4,534,784 |
| [`build-2025-10-13`](https://github.com/pakompom/SpaceRangersHD_decomp/tree/build-2025-10-13) | 2025-10-13 | Steam/GOG release | 4,995,584 |

<details>
<summary>SHA-256 checksums</summary>

Universe update (2026-11-28):

```text
041e2e4eef742d75e7eb42b48757e6e537c630200976223b59151d88f3e81215
```

Steam/GOG release (2025-10-13):

```text
83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98
```

</details>

**AI disclosure:** This decompilation project was carried out almost entirely by
GPT-6 and GPT-6.2 Astra in Codex, with some human steering.

Install the [prerequisites](docs/development.md#setup), then run:

```sh
python3 setup/setup.py
./pasmatch/pasmatch verify
```

[pasmatch](https://github.com/pakompom/pasmatch) is pinned as a submodule.
Clone with `--recurse-submodules`, or run `git submodule update --init` before
setup. Setup prepares Delphi and builds the CLI; verification checks the complete
executable against the original SHA-256.

[Development and progress reports](docs/development.md) ·
[Pascal annotations](https://github.com/pakompom/pasmatch/blob/main/docs/declarations.md)

For IDA users, a [single-file import](docs/development.md#standalone-import-no-project-toolchain)
provides the full declaration sync without installing the project toolchain.

See also:

- [pasmatch](https://github.com/pakompom/pasmatch) - the shared Pascal compilation and matching tools.
- [Cossacks3_decomp](https://github.com/pakompom/Cossacks3_decomp) - recovered Delphi and Free Pascal source for Cossacks 3.
- [SpaceRangers1_decomp](https://github.com/pakompom/SpaceRangers1_decomp) - the companion decompilation of Space Rangers 1.
- [okgf](https://github.com/pakompom/okgf) - a portable C reimplementation of
  the game's `okgf.dll`, useful for ports to other platforms.
- [MatrixGame](https://github.com/twoweeks/MatrixGame) - the published source
  code for the 3D planetary battle engine used by Space Rangers 2, Reboot and
  Revolution.
- [SpaceRangersHD_FPC](https://github.com/pakompom/SpaceRangersHD_FPC/tree/main) - a
  reference Free Pascal port of the recovered source, limited to the fixes needed
  to run the game across operating systems and CPU architectures.
- [SpaceRangersHD_FPC (personal)](https://github.com/pakompom/SpaceRangersHD_FPC/tree/personal) -
  a customised version of the Free Pascal port with performance optimisations
  and extra features.

Unofficial; not affiliated with the game's developers or publisher.
See [rights and attribution](NOTICE.md) and the [tooling license](LICENSE).

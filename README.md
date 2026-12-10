# Space Rangers HD: A War Apart - Decompilation

*Космические рейнджеры HD: Революция*

Recovered Delphi source for the **13 October 2025 Steam/GOG release**, compiling
to a **byte-for-byte identical** `Rangers.exe`. This checkout follows the
`build-2025-10-13` branch; the newer Universe release lives on
[`main`](https://github.com/pakompom/SpaceRangersHD_decomp/tree/main).

| Target | Version | Executable size |
| --- | --- | ---: |
| Steam/GOG, 2025-10-13 | **2.1.2500** (file version `2.1.2500.0`) | 4,995,584 bytes |

SHA-256 of the matching target:

```text
83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98
```

The maintained Pascal compiles directly with Delphi 2007. The shared Rust
compiler and matching tools are pinned in the `pasmatch/` Git submodule.

Install the [prerequisites](docs/development.md#setup), initialize the
[shared toolchain](docs/development.md#shared-toolchain), then run:

```sh
python3 setup/setup.py
./pasmatch/pasmatch verify
```

Setup prepares the compiler and builds the CLI. Verification compares the whole
executable with the target checksum. `./pasmatch/pasmatch match` supplies routine-level
diagnostics while working on the recovered source.

[Development and matching](docs/development.md) ·
[Pascal annotations](docs/declarations.md)

**AI disclosure:** This decompilation project was carried out almost entirely by
GPT-6 and GPT-6.2 Astra in Codex, with some human steering.

Unofficial; not affiliated with the game's developers or publisher.
See [rights and attribution](NOTICE.md) and the [tooling license](LICENSE).

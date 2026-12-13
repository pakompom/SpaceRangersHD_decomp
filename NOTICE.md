# Attribution and rights

This project is an independent reconstruction. It is not affiliated with or
endorsed by the game's developers or publisher, and does not grant rights to
the original game, its assets, or third-party software.

- Developers: SNK Games, Elemental Games and Katauri Interactive.
- Publisher: Fulqrum Publishing.
- © 2013 Fulqrum Publishing Ltd. All rights reserved.
- © 2024 СНК-Games.

The MIT license covers original project-authored material in `setup/`,
`tools/`, `tests/`, `docs/`, `.github/`, `port/cpp/` (excluding
`port/cpp/third_party/`, which keeps its own licenses), and the root files
listed in `LICENSE`.  It excludes `source/`, `reference/`,
`setup/delphi/native-*.tsv`, and any
recovered or third-party material elsewhere in the repository. Existing notices
and license terms continue to apply, including Walied Othman's notices and terms
in FGInt and FGIntRSA. The shared `pasmatch/` submodule has its own licensing
terms.

Adapted `port/cpp/` files derived from `platform/vita` of the Max Payne 2 Vita
project (`/home/ing156/projects/maxPayne2VitaPC`, branch `t017-main-core-cpu`,
commit `98ef8a62805d07abd2dad48f52dda5e368f25b18`) are provided under the MIT
license by permission of the code owner (ing156, 2026-12-08), with attribution
to that project and commit. The files covered are:

- `platform/vita/gxm_common.h`, `platform/vita/gxm_common.c`,
  `platform/vita/tex_gpu.h`, `platform/vita/tex_gpu.c`;
- if needed: `platform/vita/shaders/clear_v.cg`, `platform/vita/shaders/clear_f.cg`,
  and build glue from `platform/vita/CMakeLists.txt` (lines 35–122, 135–143,
  145–152).

This permission covers only the adapted source code listed above. No Max Payne 2
game assets, `.gxp` shaders, or scene, game and module code are transferred or
licensed here.

Sony's `psp2cgc.exe` is a proprietary tool used externally for shader builds and
is not distributed with this project.

The on-screen keyboard model, geometry and key handling in
`port/cpp/src/game/session/ascii_keyboard.cpp` follow the custom keyboard of
Vitagram (https://github.com/ing156/VitaPlane.git, commit
`907566e3f86a7bef63f466a6531ca7462927af5a`), Copyright (c) 2026 VitaGram starter
contributors, MIT license. Only the model, the layout geometry and the key
handling were carried over; the rendering was written for this project's CPU
BGRA frame and no Vitagram source file, emoji, i18n, theme or system IME code is
included.

Delphi, its runtime libraries, and the downloaded tools remain subject to their
respective owners' terms. Download locations identify reproducible inputs and
are not an assertion that those inputs are freely licensed. Compiler binaries,
game executables, game data, and IDA databases are not included in Git.

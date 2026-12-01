# ygo-card-simulator

[![CI](https://github.com/Gamers-Blended/ygo-card-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/Gamers-Blended/ygo-card-simulator/actions/workflows/ci.yml)

Yu-Gi-Oh! booster pack simulator: Qt 6 / QML, C++20, CMake.
The full plan is in [`docs/ygo-booster-sim-design.md`](docs/ygo-booster-sim-design.md).

## Status

Roadmap stages (design doc Section 10):

- [x] Stage 0: Repo scaffold, Qt Quick window, CI on Linux and Windows
- [x] Stage 1: Odds engine library, GoogleTest unit tests, console demo
- [ ] Stage 2: Sync Service (card data and images from ygoprodeck, cached locally)
- [ ] Stage 3: Collection and persistence (SQLite, save files)
- [ ] Stage 4: Basic QML binder view
- [ ] Stage 5: Paged flip-through binder
- [ ] Stage 6: Pack-opening animation
- [ ] Stage 7: Sparkle VFX and SFX on foil reveal
- [ ] Stage 8: Autosave and save/load round-trip tests
- [ ] Stage 9: Polish, more sets, packaging

## Build

Needs:
- Qt 6.10 or newer (Qt Quick), from the Qt installer
- CMake 3.18 or newer, and a C++20 compiler (GCC 13, MSVC 2022)
- [vcpkg](https://github.com/microsoft/vcpkg), with the `VCPKG_ROOT` environment variable pointing at it.
  CMake uses it to install nlohmann/json and GoogleTest (see `vcpkg.json`)

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<path to Qt>/gcc_64
cmake --build build/release
./build/release/appygoCardSimulator
```

CMake options:
- `-DYGO_BUILD_TESTS=OFF`: skip the unit tests (and the GoogleTest download)
- `-DYGO_WARNINGS_AS_ERRORS=ON`: compiler warnings in our code fail the build (CI uses this)

## Notes

Stage 0
- `vcpkg.json` lists what the project needs.
- `builtin-baseline` pins which versions. It's a commit of the vcpkg registry, and every dependency resolves to the version recorded at that commit.
- Without the pin, a "classic mode" global install would drift over time.
- The libraries install per project into the build folder, which is why `vcpkg_installed/` is already in `.gitignore`.
- Ubuntu's desktop session reads environment variables from: `mkdir -p ~/.config/environment.d && echo 'VCPKG_ROOT=$HOME/vcpkg' > ~/.config/environment.d/vcpkg.conf`
- Log out and back in.
- Reconfigure Qt Creator's build folder: **Build** → **Clear CMake Configuration**, **Run CMake**

Stage 1
- To try demo:
  ```
  ~/Qt/Tools/CMake/bin/cmake --build build/cli && ./build/cli/odds_demo
  // or
  odds_demo <config> [packs] [seed]
  ./build/cli/odds_demo data/LOB.json
  ./build/cli/odds_demo data/LOB.json 3 12345
  ```
- To run tests:
  ```
  ~/Qt/Tools/CMake/bin/cmake --build build/cli
  ~/Qt/Tools/CMake/bin/ctest --test-dir build/cli --output-on-failure
  ```
  - Or run `./build/cli/tests/odds_tests`
  - Or in Qt Creator, Tools > Tests > Run All Tests
- CI (`.github/workflows/ci.yml`) clones vcpkg, caches its built packages between runs, builds with
  warnings as errors, then runs the unit tests and `odds_demo data/LOB.json 1000 1` on Linux and Windows.

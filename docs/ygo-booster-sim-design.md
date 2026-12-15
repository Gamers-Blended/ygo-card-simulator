# Yu-Gi-Oh! Booster Pack Simulator — Design Document

## 1. Overview

A local, cross-platform (Windows + Linux) C++ desktop application that simulates opening Yu-Gi-Oh! booster packs using real card data and rarity odds pulled from [ygoprodeck.com](https://ygoprodeck.com), with a binder/collection system and animated pack-opening sequence.

**Project purpose:** this is a learning project. The primary goal is to gain hands-on C++ experience (coming from little/no prior C++ background), built incrementally, milestone by milestone, in a public GitHub repo, using Claude Code as a step-by-step development partner. Feature completeness matters less than building understanding at each stage — the roadmap in Section 10 is written with that in mind.

## 2. Compliance Note (Read First)

ygoprodeck's API guide requires:
- Downloading and storing all API data locally — do not call the API on every action.
- Never hotlinking images — download and host them yourself.
- Respecting the 20 requests/second rate limit (a 1-hour IP block follows violations).

**Design implication:** the app performs an explicit "Sync Card Database" action (on first run / on demand), caches everything locally, and is fully offline-capable afterward. The network layer never sits in the hot path of opening a pack.

## 3. Feature-to-System Mapping

| # | Feature | Owning System |
|---|---|---|
| 1 | Pull images/info from ygoprodeck | Sync Service (network layer) |
| 2 | Pack odds matching real rarity distribution | Odds Engine |
| 3 | Save/load to external `.sav` | Persistence Layer |
| 4 | Binder, 9 cards/page, unlimited pages, paged flip-through | Collection/Binder System + QML UI |
| 5 | Pack-opening animation + sparkle VFX/SFX | QML Render/Animation Layer |
| 6 | Autosave on each opening | Persistence Layer |
| 7 | Add new cards to binder | Collection/Binder System |
| 8 | Update card count in collection | Collection/Binder System |

## 4. Decisions Locked In

| Decision | Choice | Notes |
|---|---|---|
| GUI framework | **Qt/QML (pure QML, no Widgets)** | Whole UI, including the app shell, is Qt Quick + Qt Quick Controls. C++ backend exposed to QML via `QObject`-derived models/context properties; QML handles declarative animation (flip, slide, particles) |
| Binder UI | **Paged flip-through** (not infinite scroll grid) | Each page = 9 cards (3x3), page-turn transition between pages |
| Per-set odds tables | **User-supplied incrementally** | Odds Engine reads from a config file/table per set; new sets can be added without code changes — see Section 7 |
| Distribution baseline | Portable zip (Windows) + AppImage (Linux) | Installer/package manager entries are a later, optional polish step |
| Qt linking | **Dynamic linking** | Avoids LGPL static-linking obligations; use `windeployqt` / `linuxdeployqt` to bundle Qt libs alongside the exe |
| Small dependency linking | **Static** (nlohmann/json, SQLite, miniaudio, cpr) | These are header-only or permissively licensed; static linking simplifies distribution with no licensing complications |
| Dependency management | **vcpkg manifest mode** (`vcpkg.json`) | Reproducible, isolated per-project installs; single source of truth for local + CI builds — avoids "classic mode" version drift between machines. GoogleTest is an optional `tests` feature, enabled by the CMake option `YGO_BUILD_TESTS` (ON by default) |
| Sparkle VFX | **QML `ParticleSystem`** | Native QtQuick particle module, no custom shader needed for stage 7 |
| Save file location | **OS-standard convention** — see Section 8 | Matches user expectations on each platform; avoids polluting install directory or home folder root |

## 5. Recommended Stack

| Layer | Choice | Why |
|---|---|---|
| Language/Build | C++20, CMake + vcpkg (manifest mode) | Reproducible cross-platform builds via `vcpkg.json`; standard for a Qt+CMake project |
| GUI/Animation | **Qt 6 Quick (QML) + Qt Quick Controls for the whole UI** | `ApplicationWindow`, `StackView`, `Dialog` and `QtQuick.Dialogs` cover the shell; `Behavior`, `Transition`, `State`, and `ParticleSystem` map directly to flip/slide/sparkle requirements. One UI technology means no Widgets/QML embedding (`QQuickWidget` render overhead, focus/stacking issues) and one less Qt module to deploy |
| Networking | cpr (libcurl wrapper) | Ergonomic, used only by Sync Service |
| JSON | nlohmann/json | Simple, sufficient for small local payloads |
| Persistence | SQLite (catalog + collection) + JSON (settings) | Transactional safety, queryable collection |
| Audio | miniaudio | Single-header, no extra system deps, easy to call from C++ backend on flip/reveal events |
| Testing | GoogleTest / Qt Test | Unit-test Odds Engine + Persistence deterministically, independent of QML |
| CI | GitHub Actions (windows-latest, ubuntu-latest matrix): build, unit tests, demo and app smoke tests; compiler warnings in our code are errors in CI only (CMake option `YGO_WARNINGS_AS_ERRORS`, OFF by default) | Catch platform issues per commit; also a good early C++ learning exercise (build systems, CI config) |

## 6. Module Breakdown

```
/src
  /sync          -> HTTP calls, JSON parsing, image download/cache, rate limiting
  /catalog       -> Local card database (SQLite), set/rarity metadata
  /odds          -> Pure, engine-agnostic pack odds simulation (unit-testable, no Qt dependency)
  /collection    -> Binder model exposed to QML (QAbstractListModel), card counts, pagination
  /persistence   -> Per-OS data folder, .sav read/write, atomic writes, schema versioning
  /audio         -> SFX playback (foil reveal, card flip), triggered from C++ on QML signals
  /app           -> Main.cpp, QQmlApplicationEngine setup, context property registration
  /odds_demo     -> Console program: loads a set config, opens packs, prints rarity totals (no Qt)
/tests
  /odds          -> GoogleTest suites for src/odds, one file per source file (odds_tests)
  /sync          -> GoogleTest suites for src/sync (sync_tests)
  /persistence   -> GoogleTest suites for src/persistence (persistence_tests)
/qml
  Main.qml            -> App shell / navigation
  BinderPage.qml       -> 3x3 grid, one binder page
  BinderView.qml       -> Paged flip-through container (PathView or SwipeView)
  PackOpening.qml      -> Card-back fan-out, flip sequence, sparkle ParticleSystem
  CardDelegate.qml     -> Single card visual (front/back, flip Behavior)
```

### Dependency direction
QML views bind to C++ models/objects exposed via `qmlRegisterType` or context properties. `odds`, `catalog`, and `persistence` have **zero** dependency on Qt/QML and can be fully unit-tested headlessly — this separation is also good practice to learn early, since it keeps business logic testable independent of UI framework choice.

## 7. Odds Engine Design

**Model:** hybrid slot-based system, driven by a per-set config (data-driven, not hardcoded), so odds tables can be added/updated without recompiling:

```json
{
  "set_code": "LOB",
  "total_cards_per_pack": 9,
  "filler_slots": 8,
  "filler_pool": "Common",
  "guarantee_slots": [
    {
      "slot_index": 9,
      "table": [
        { "rarity": "Ultra Rare", "odds_denominator": 12 },
        { "rarity": "Super Rare", "odds_denominator": 6 },
        { "rarity": "Rare",       "remainder": true }
      ]
    }
  ]
}
```

Odds tables will be supplied incrementally per set — the engine should be written against this schema from the start so new sets are a data change, not a code change.

**Foil is a property of rarity, not a separate roll.** There is no per-slot foil chance. Whether a pulled card is foil comes from its rarity (in LOB: Super, Ultra and Secret Rare are foil; Rare and Common are not). Since only the guarantee slot can roll a foil rarity, "at most one foil per pack" falls out of the slot model with no extra rule. If a later set has foils that replace a filler card, model that as another slot with its own table, which is still a data change.

### Set: Legend of Blue Eyes White Dragon (LOB)

Supplied odds (converted to per-slot probabilities for the guarantee slot):

| Rarity | Advertised odds | Per-pack probability | Notes |
|---|---|---|---|
| Super Rare | 1:6 packs | 1/6 ≈ 16.67% | |
| Ultra Rare | 1:12 packs | 1/12 ≈ 8.33% | |
| Secret Rare | 1:36 packs | 1/36 ≈ 2.78% | |
| Rare | (remainder) | 1 − (1/6 + 1/12 + 1/36) = 26/36 ≈ 72.22% | Fills the guarantee slot when none of the above hit |

```json
{
  "set_code": "LOB",
  "total_cards_per_pack": 9,
  "filler_slots": 8,
  "filler_pool": "Common",
  "guarantee_slots": [
    {
      "slot_index": 9,
      "table": [
        { "rarity": "Secret Rare", "odds_denominator": 36 },
        { "rarity": "Ultra Rare",  "odds_denominator": 12 },
        { "rarity": "Super Rare",  "odds_denominator": 6 },
        { "rarity": "Rare",        "remainder": true }
      ]
    }
  ]
}
```

**Implementation note:** advertised "1 in N packs" odds are the *overall* chance of seeing that rarity in a pack, so the engine uses each `1/N` directly as that rarity's probability. The entry marked `"remainder": true` gets whatever probability is left over (a "1 in N" table must have exactly one remainder entry, so its chances always add up to 1). Then **one uniform roll** in `[0, 1)` picks the rarity by walking the cumulative probabilities.

Do **not** model this as sequential "roll down from rarest" checks (roll 1/36 for Secret, on a miss roll 1/12 for Ultra, and so on). Each later roll only happens when the earlier ones missed, so it under-delivers every rarity after the first: Ultra comes out at (35/36)·(1/12) ≈ 8.10% (≈1:12.3) instead of 8.33%, and Super at ≈ 14.85% (≈1:6.7) instead of 16.67%.

**Only "1 in N" odds are supported** (no relative weights). Every rarity printed on a pack is advertised as "1 in N", and the remainder entry covers the one rarity with no printed odds, so weights were removed in Stage 1 as unused. At load time, validate each table and reject the config (throw `ConfigError`) if:
- it has no entries, or an entry has no rarity name;
- a "1 in N" has N < 1;
- it doesn't have exactly one remainder entry;
- the "1 in N" probabilities add up to more than 1 (with a 1e-9 tolerance for floating-point rounding).

Before that, the loader rejects the file itself (also `ConfigError`, with the location in the message, e.g. `guarantee_slots[0].table[2]: ...`) if it isn't valid JSON, if a field is missing, has the wrong type or is an empty string (counts and `slot_index` must be whole numbers), or if a table entry doesn't have exactly one of `odds_denominator` or `"remainder": true`. Unknown fields are ignored, so later stages can add fields without breaking older files.

**Why each guarantee slot has a `slot_index`.** `filler_slots` says how many filler cards a pack has and a slot's `table` says what it can roll, but only `slot_index` says *where* in the pack that card goes (1-based). Opening a pack starts with every position as filler, then overwrites each guarantee slot's position with its rolled rarity:

```
start:   [C][C][C][C][C][C][C][C][C]   9 filler Commons
slot 9:  [C][C][C][C][C][C][C][C][R]   position 9 overwritten with the rolled rarity
```

Writing the position in the file, rather than relying on a hidden rule like "guarantee slots go last", matters because:
- **Reveal order:** cards flip one at a time (Section 9). In a real LOB pack the rare is the last card, and `"slot_index": 9` keeps that big reveal at the end.
- **Several guarantee slots:** later sets may have, say, a rare slot *and* a separate foil slot. Each gets its own table and position, and mistakes (a position outside the pack, two slots claiming the same position) can be caught at load time.
- **Data, not code:** a set that puts its rare somewhere else is a one-number change in its JSON, not a code change.

(The alternative, "guarantee slots fill the last positions in listed order", would save one line per slot but hide the layout in code. It was rejected in Stage 1.)

A pack's layout is also rejected with `ConfigError` if it has no cards, if `filler_slots` plus the number of guarantee slots doesn't equal `total_cards_per_pack`, or if a guarantee `slot_index` is outside the pack or used twice. Positions not claimed by a guarantee slot are filler. This check (`validatePackLayout`) runs when the config is loaded, so a bad file fails at startup with its file name in the message, and again in `openPack`, because a config built in code skips the loader and a bad `slot_index` would otherwise write outside the pack (undefined behaviour). The check is cheap, so running it twice costs nothing noticeable.

**Key edge case:** seed `std::mt19937` once per session (or persist RNG state) — do not reseed per pack, or rapid "open all" clicks with a time-based seed can produce correlated results.

**Same seed, same packs only on the same compiler.** `std::mt19937` produces the same raw numbers everywhere, but the standard leaves the algorithm of distributions like `std::uniform_real_distribution` up to each library, so GCC and MSVC can turn the same seed into different rolls. The unit tests therefore never check exact roll results. They use tables with a certain outcome, compare two openers given the same seed, or check that rarity frequencies over 1,000,000 rolls land within 5 standard deviations of the advertised odds. A seed printed by `odds_demo` repeats a run on the same build only.

## 8. Persistence Design

- **Card catalog cache:** SQLite table, keyed by card ID + image URL hash (handles ygoprodeck art updates without orphaning cached images).
- **User collection:** SQLite table `owned_cards(card_id, count, first_acquired_at)` — feature 8 (update count) becomes a single `UPDATE ... SET count = count + 1`.
- **Save file (`.sav`):** wraps SQLite state + a schema version field, written via **write-to-temp-then-atomic-rename** on every autosave to prevent corruption on crash/power loss.
- **Versioning:** schema version present from v1, with a migration path for future field additions.
- **Save file location (OS-standard convention):**
  - **Windows:** `%APPDATA%\YgoBoosterSim\` (i.e. `C:\Users\<user>\AppData\Roaming\YgoBoosterSim\`) — standard per-user application data location on Windows.
  - **Linux:** `$XDG_DATA_HOME/ygo-booster-sim/`, falling back to `~/.local/share/ygo-booster-sim/` when `XDG_DATA_HOME` is unset, empty or a relative path (the spec says to ignore those) — the XDG Base Directory spec convention followed by most modern Linux apps.
  - Both cases: create the directory on first run if it doesn't exist; store the `.sav` file and the local SQLite card-catalog cache in this same directory (separate files, not one blob) so a corrupted save doesn't require re-syncing the entire card database.

## 9. Animation Sequence (Feature 5, QML-specific)

1. Pack asset appears; on tap/click, 9 `CardDelegate` items animate out from the pack using a `Behavior on x/y` or `ParallelAnimation`, fanning into position.
2. Cards flip face-up one at a time (sequenced via `SequentialAnimation` + `PauseAnimation` between each), using a `RotationAnimation` on the `y` axis with a texture swap at 90°.
3. On flip completion, if the revealed card's rarity is a foil rarity (e.g. Super/Ultra/Secret Rare): trigger a QML `ParticleSystem` (sparkle) + emit a signal to C++ to play the chime SFX via miniaudio.
4. On full reveal, C++ backend triggers autosave (feature 6) before returning to binder/menu.
5. Binder page turns (`BinderView.qml`) use a `PathView` or `SwipeView` with a page-curl-style `Transition` between pages.

## 10. Learning Roadmap (Step-by-Step Milestones)

Written as incremental, independently-committable stages — each stage should end with something that builds, runs, and can be pushed to GitHub before moving to the next. Suggested as a rough order; adjust pace as comfort with C++ grows.

| Stage | Goal | New C++/tooling concepts introduced | Status |
|---|---|---|---|
| 0 | Repo scaffold: CMake "hello world" Qt Quick window, GitHub repo + Actions CI building on Windows & Linux | CMake basics, Qt/QML project structure, CI config | ✅ Done |
| 1 | Odds Engine as standalone library + GoogleTest unit tests, no UI at all (console print of simulated pulls) | Classes, structs, `std::vector`, RNG (`<random>`), unit testing | ✅ Done |
| 2 | Sync Service: fetch + cache one set's card data + images from ygoprodeck to local SQLite/disk | HTTP client usage, JSON parsing, file I/O, error handling |  |
| 3 | Collection/Persistence layer: SQLite schema, add/query owned cards, atomic save file writes | RAII, smart pointers, exception safety, SQLite C++ wrapper |  |
| 4 | Basic QML binder view (static, non-paged) rendering cached card images from the collection model | Qt model/view (`QAbstractListModel`), C++/QML interop |  |
| 5 | Paged flip-through binder UI | `PathView`/`SwipeView`, QML transitions |  |
| 6 | Pack-opening animation (no VFX/SFX yet) — cards slide out and flip | QML `SequentialAnimation`, signals/slots between QML and C++ |  |
| 7 | Sparkle VFX + SFX on foil reveal | QML `ParticleSystem`, miniaudio integration |  |
| 8 | Autosave wiring + full save/load round-trip testing | Integration testing, schema versioning in practice |  |
| 9 | Polish pass: multiple sets, incremental odds tables added, packaging (portable zip / AppImage) | Deployment tooling (`windeployqt`, AppImage), packaging |  |

## 11. Suggested Repo & Workflow

```
/repo-root
  CMakeLists.txt
  /src, /qml         (see Section 6)
  /tests             -> GoogleTest suites (odds, persistence)
  /data              -> per-set odds config JSON files (added incrementally)
  /docs              -> this design doc, ADRs (Architecture Decision Records) as decisions evolve
  .github/workflows/ -> CI build matrix
  .gitignore         -> build/, vcpkg_installed/, *.sav (user save files), *.db (local SQLite catalog cache) — keep both out of the repo
  README.md          -> build instructions, project status/roadmap checklist
```

**Working with Claude Code, stage by stage:**
- One feature branch per roadmap stage (`stage-1-odds-engine`, `stage-2-sync-service`, etc.), merged to `main` via PR once it builds + tests pass — good practice to build even solo, and keeps history readable.
- Ask Claude Code to explain unfamiliar C++ idioms as they're introduced (smart pointers, RAII, move semantics) rather than just accepting generated code — since the goal here is learning, not just shipping.
- Commit early and often within a stage; small, working commits make it easy to roll back if a Claude Code-driven change introduces something you don't understand yet.
- Keep Section 10's stage boundaries as PR boundaries — each PR should be independently buildable and testable, which also keeps CI meaningful from stage 0 onward.

## 12. Open Questions / Next Steps

- [x] Sparkle VFX approach — QML `ParticleSystem` confirmed.
- [x] Dependency management mode — vcpkg manifest mode confirmed.
- [x] First per-set odds table — LOB provided (Section 7); validates the "1 in N + remainder" schema pattern for future sets.
- [x] Save file location convention — OS-standard paths confirmed (Section 8).
- [ ] Additional set odds tables to be supplied incrementally as they're provided — each new set should reuse the LOB schema pattern ("1 in N" odds with one remainder entry, resolved to one probability table and a single roll).
- [x] `.gitignore` excludes the local SQLite catalog cache (`*.db`) in addition to `*.sav` — it's regenerable via Sync Service and shouldn't be committed.
- [ ] Reject duplicate rarity names within one table at load time (currently accepted; noticed in Stage 1).
- [ ] Which rarities are foil, per set (needed in Stage 7): likely a `foil_rarities` list in the set JSON (see "Foil is a property of rarity" in Section 7).
- [ ] Turn on the `ygo_warnings` target (and so warnings-as-errors in CI) for the Qt app once it has real C++ code (Stage 4).
- [ ] Move Windows CI from Qt 6.10.3 to 6.12 once aqtinstall supports Qt's new Windows download layout (see the comment in `ci.yml`).
- [ ] Optional learning exercises from Stage 1: model `RawRarityEntry` with `std::variant`; replace the cumulative walk in `rollSlot` with `std::discrete_distribution`.
- [ ] Pick the right artwork per set (noticed in Stage 2a). ygoprodeck has no link between a printing (`card_sets`) and an image (`card_images`): images are per artwork, not per printing, and are repeated once per printing in a set query. `parseCardInfo` keeps only the first image, but the order isn't reliable: in the LOB query Dark Magician comes back as id `36996508` with that artwork first, while a by-name query gives `46986414` first. 9 of LOB's 126 cards have several artworks (Dark Magician, Blue-Eyes, Red-Eyes, Celtic Guardian, and five with 2). Likely fix: keep every distinct artwork in `Card`, and add an optional per-set override in the set JSON (e.g. `"artworks": { "Dark Magician": 46986414 }`). Related: the card `id` changes with the query, which matters once it names cached images and keys the collection (Stage 3).
- [ ] Map printings to pack contents (noticed in Stage 2a): LOB cards have up to three LOB printings (`LOB-001`, `LOB-E001`, `LOB-EN001`) whose rarities don't always agree, and LOB has a "Short Print" rarity that `data/LOB.json` doesn't list. Decide which printing defines a card's rarity in a pack, and whether Short Prints count as filler Commons.

---
*This document reflects design decisions made through planning; treat as a living reference — update it as stages are completed and decisions evolve.*

# Changelog

All notable changes to this plugin are documented here.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.3.0] - unreleased

For Tarinoi 0.9.15. Data format stays `2.0.0`.

### Added
- **Unreal Engine 5.9**, alongside 5.8. The `.uplugin` no longer pins an engine
  version, which made 5.9 prompt, or refuse the plugin in unattended runs.
- **Pass/fail output selectors.** An output selector that returns `true`
  follows the pin named `pass` (or `true`), and `false` follows `fail` (or
  `false`). A selector can also be a condition, built as an input pin's is. A
  string still names its pin exactly. A result with no wired pin to follow is
  an error that ends the dialogue (`OnDialogueError`).
- **Values in lines.** `{{ … }}` in a line's text is filled in when the line
  is shown: variables, list options, entities and entity fields, calls to pure
  functions, operators, and `||` / `??` fallbacks. `FTarinoiDialogueLine::Line`
  and `FTarinoiDialogueChoice::Line` are the rendered text; `LineRaw` is the
  text as written. A value with a syntax error is shown as written; one that
  resolves to nothing renders empty; each problem is logged once.
- **Operators** in conditions, function arguments and line values: `+ - * / %`,
  `< <= > >=`, `== !=`, `&& || ??`, unary `!` and `-`, with Tarinoi's rules:
  numbers are floating point, nothing converts between types, division by zero
  is an error.
- **Entity fields**: `Ent.template.group.entity.payload.data.rank` and the
  like, in conditions, arguments and lines. A function receives the field's
  value. Dictionary entries are named by key; list-reference fields read as the
  option's value.
- **Nested calls** as arguments, and `Card.<document id>` for card arguments.
- **Visit counts**: `UTarinoiRuntime::VisitCounts` (card id → count) counts
  each card the flow leaves; save it with the game and restore it on load.
  `GetVisitCount` and `GetContextCardId` read it.
- **Core functions 0.2.0**: `SetFlagTo`, `Min`, `Max`, `Clamp`, `Abs`,
  `Round`, `RoundToPlaces`, `Floor`, `Ceiling`, `Truncate`, `Random`,
  `RandomInteger`, `Chance`, `NumberToString`, `StringToNumber`, `CardVisited`
  and `CardVisitCount`. An existing core functions scaffold (`.h` and `.cpp`)
  is yours and is not overwritten: delete both and regenerate to get the new
  set, or merge by hand.
- The user guide for this version ships with the plugin, in `Tarinoi/Docs/`.

### Changed
- **Conditions fail closed.** A condition that doesn't parse, fails to
  evaluate, or isn't true or false is now false (and logged once). 0.2.0
  treated a condition it couldn't parse as passing.
- `Card.CurrentContextCard` is the card whose condition, call or line is being
  evaluated. It used to be the card whose connections were being followed, so a
  candidate's input condition saw the card before it.
- Only a card data value that is, as a whole, one `Fn.*` call runs as a side
  effect. A line that merely contains `Fn.` is text.
- Codegen reserves the parameter names of the overrides it writes (`Name`,
  `Value`, `Args`, `OutResult`): a variable called `name` becomes `VarName`.

### Fixed
- On 5.9, an empty string was stored as SQL NULL, which failed the whole sync
  transaction on a NOT NULL column.
- Whole numbers in line values were written in exponent form (`1e+01`).
- A variable called `name` generated code that didn't compile.

## [0.2.0] - 2026-09-28

First public release, numbered to match the Godot and Unity plugins.

### Added
- Sync from the Tarinoi documents API into a local SQLite database (the engine's SQLiteCore),
  incrementally, with the two-layer committed/uncommitted merge and a data-format version gate.
  The API token is stored outside the project, owner-readable only.
- `UTarinoiRuntime`: plays dialogue with the same traversal rules as in-app playback, raising
  Blueprint-assignable events for lines, choices, errors and the end of a dialogue.
  `UTarinoiSubsystem` owns and configures it per game instance.
- The Tarinoi expression language, `FTarinoiValue`, and Blueprintable binding collections for
  functions, variables and entities, keyed on case-sensitive collection identifiers.
- Codegen: typed C++ binding classes for the synced declarations (BlueprintNativeEvent per
  function, a UPROPERTY per variable), key constants for lists and entities, and a scaffold of
  the core functions (`Fn.tarinoi.*`) reference implementation, written once for you to edit.
  A validator reports what regenerating would change.
- Editor tooling: Tools > Tarinoi (Sync, Regenerate/Check Bindings, Export Snapshot, Clear Local
  Content, Set API Token), an API token row in Project Settings, the Tarinoi message log, and a
  `-run=Tarinoi` commandlet.
- Offline mode, playing a snapshot exported to `Content/Tarinoi` and staged into the build.
- A quickstart: `ATarinoiQuickstartGameMode` with a C++-built UMG interface (entry-point picker
  and dialogue transcript), `UTarinoiDialogueTrigger` and `ATarinoiDialogueVolume`, and
  `Tarinoi.*` console commands.
- Automation tests for all of the above, including a compiled golden fixture of generated code.

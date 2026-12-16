# Easy-Code 0.1.1 Beta

Patch release that keeps Easy-Code in step with Bravo 0.1.2-beta (Easy-Script
sidequests E1-E14) and fixes two sharing issues.

## What's new in 0.1.1-beta

- **Lint drift guard follows the Bravo 0.1.2 runtime**: the built-in name table moved to
  `easyScriptBuiltins()` (`kBuiltins`); the test now reads it there, so the shared
  keyword / built-in / button tables stay verified against the real runtime.
- **Lint suggestion helper**: "no diagnostic" and "diagnostic with no suggestion" are
  distinguished, so unknown calls without a close match no longer get an empty hint or a
  stray separator.
- **Formatter parity with `bravo --format`**: semicolons attach to the previous statement
  and get one trailing space (`df = rdf[k]; dr = rdr[k]`); strings and comments are still
  untouched, formatting is idempotent, and Bravo's `examples/*/src/main.es` scripts are
  canonical under both formatters.
- **Version 0.1.1** in `--version`, file properties, installer and package scripts.

## Downloads

| File | Notes |
| --- | --- |
| `EasyCode_Setup_0.1.1.exe` | Windows installer (per user, no admin prompt) |
| `EasyCode_Windows_0.1.1.zip` | Portable Windows build (Qt runtime included) |

Both files are built into `releases/` (git-ignored build output) and attached to the
GitHub prerelease `v0.1.1-beta`.

## Verification

- 5/5 CTest targets pass (`test_lint`, `test_format`, `test_cli`, `test_runtime`,
  `test_ui`) against Bravo 0.1.2 sources (`BRAVO_SOURCE_DIR`).
- Installer smoke test: silent install into a temporary folder, installed
  `EasyCode.exe --version` reports `Easy-Code 0.1.1`, silent uninstall removes the files,
  Start Menu folder and registry keys.
- Not tested: interactive installer wizard pages, in-place upgrade, desktop shortcut
  click-through, macOS/Linux builds (Windows only).

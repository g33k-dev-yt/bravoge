# Easy-Code reference

What Easy-Code knows about EasyScript, and what it deliberately leaves to the Bravo runtime.

## The language Easy-Code checks against

EasyScript is defined by the Bravo runtime (`Bravo/Source/src/bravo_core/`). Easy-Code
keeps its own copies of the three runtime tables and `test_lint` fails when they drift
from the runtime sources.

### Keywords (14)

`let`, `function`, `if`, `else`, `while`, `for`, `in`, `return`, `true`, `false`, `nil`,
`and`, `or`, `not`

### Built-in functions (20)

| Name | Name | Name | Name |
| --- | --- | --- | --- |
| `clear` | `pixel` | `rect` | `outline` |
| `line` | `text` | `camera` | `button` |
| `button_pressed` | `button_released` | `play` | `stop_audio` |
| `random` | `random_seed` | `save_get` | `save_set` |
| `log` | `sprite` | `map_draw` | `language` |

### Button names (8)

`up`, `down`, `left`, `right`, `a`, `b`, `start`, `select`

### Shape of a script

```text
# comment
let speed = 60

function helper(a) {
    return a + 1
}

function update(dt) {
    if button("left") {
        log("left")
    }
}

function draw() {
    clear(0)
    text(4, 4, "SCORE", 7)
}
```

Rules that matter in the editor:

- Source is ASCII only. The Bravo lexer rejects characters outside ASCII, and the 3x5
  bitmap font covers `A-Z`, `0-9` and a small set of punctuation.
- Strings use double quotes and cannot span lines.
- `#` starts a comment that runs to the end of the line.
- Braces `{}` open and close blocks; parentheses and brackets must balance too.
- Indentation is not significant to the runtime, but Easy-Code standardises on 4 spaces.

## Live lint

`lintEasyScript()` in `src/easycode/core/lint.cpp` is a conservative scanner, not a
parser. It reports:

| Severity | Finding |
| --- | --- |
| Error | A double-quoted string that is not closed on its line |
| Error | A closing `)`, `]` or `}` with nothing to close |
| Error | A `(`, `[` or `{` that is never closed |
| Error | A non-ASCII character, with a hint to use a plain ASCII letter |
| Warning | A call `name(` where `name` is not a keyword, built-in, or declared `function` in the file, with a "Did you mean ...?" hint when a close name exists |

It does not report variable typos, argument counts or types, and it never executes code.
The same rules live in BravoGE (`easyscript_lint.cpp`); keeping them identical means a
script flagged in one tool is flagged in the other.

## Formatter

`formatEasyScript()` in `src/easycode/core/format.cpp` is deterministic and idempotent.
It:

- uses 4 spaces per indentation level, computed from real braces outside strings and
  comments;
- dedents lines that start with `}` (including `} else {`);
- collapses runs of spaces/tabs outside strings and comments to one;
- puts one space around binary operators (`=`, `+`, `-`, `*`, `/`, `%`, comparisons,
  compound assignments) and around word operators (`and`, `or`, `not`);
- keeps unary `-`, `+`, `!` attached to their operand;
- writes calls as `name(` and keywords as `if (` / `while (` / `for (`;
- removes spaces after `(`, `[` and before `)`, `]`, `,`; one space after `,`;
- leaves everything inside double-quoted strings and comments unchanged;
- converts CRLF to LF, strips trailing whitespace, collapses runs of blank lines to one,
  removes leading/trailing blank lines and ends a non-empty file with one newline.

It never splits, joins or reorders lines.

## Check and Run

| Action | Command | Notes |
| --- | --- | --- |
| Check (F7) | `bravo --check <script>` | Unsaved or dirty buffers are written to a temporary `check.es` first. Runs in a temporary working folder. |
| Run (F5) | `bravo --dev <script>` | The script must be saved first; Run saves it if it is dirty, then starts the runtime detached. |

Output from Check goes to the **Output** tab with the exact command, Bravo's own text, and
an `Exit code N - check passed` / `check failed` line.

## Kind of truth

`bravo --check` is the runtime's own check; Easy-Code's live lint is a fast, conservative
pre-check while typing. A warning in Easy-Code does not mean Bravo will refuse the script,
and a clean lint does not replace Check - only Bravo decides whether a script runs.

## Settings

Stored with `QSettings` under organisation `Moron Bytes`, application `Easy-Code`
(registry `HKCU\Software\Moron Bytes\Easy-Code` on Windows):

| Key | Meaning |
| --- | --- |
| `runtime/path` | Optional explicit path to `bravo.exe` chosen in Settings |
| `recentFiles` | Up to 8 recently opened files |
| `lastDir` | Last folder used by Open / Save |
| `window/geometry` | Saved window size and position |

## CLI

```
EasyCode --lint <file.es>
```

Prints one line per issue in the form:

```
<file>:<line>:<column>: <error|warning>: <message> [Did you mean "<name>"?]
```

followed by a summary line, and exits `0` when clean, `1` when there are issues and `2`
for bad arguments or an unreadable file.

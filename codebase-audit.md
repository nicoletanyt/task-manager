# Codebase audit: cpp-calendar

Audited at commit `319b1e9` ("added priority for tasks"), 25 December 2026.

This covers all of `src/`, plus the FTXUI behaviour it relies on, checked in the vendored source. Nothing was built or run, so every bug below comes from reading the code. Reproduce each one before fixing it.

**Status:** all five phases are done. The findings and line numbers below describe the code as it was at that commit. Where the result differs from the proposal: `src/` stayed flat instead of getting folders, and `listItem()` became a part of `selectableList()`.

## Action plan summary

| Phase | Goal | Fixes |
|---|---|---|
| 1. Protect data | A failed save or load can't destroy `todo.txt` | B1, B4, build setup |
| 2. Fix input | One input component that submits immediately | B2, B3, redundant input state |
| 3. Split `tasks` | Model, file format and view are separate and tested | B5, B6, B7, include cycle |
| 4. Share the UI | Lists, panels and priority styling are written once | UI duplication, leaked layout sizes |
| 5. Clean up | Small performance and consistency fixes | Everything left |

Section 5 has the steps. Phase 1 stands alone and should come first.

## 1. Overall assessment

**This is a good codebase with one overgrown module (`tasks`), copied UI patterns, and a few real bugs.** It needs targeted extraction, not a re-architecture.

### Strengths to keep

- `date.*` is pure, UI-free and easy to test.
- Threading in `GoogleSync` is careful. Only the UI thread touches `AppState`, results are posted back, and the thread member is declared last.
- OAuth is done properly: PKCE and a state check, secrets passed through stdin, a private token file, and control characters stripped from event text.
- `theme::` colours, `panel()` and `inputField()` are already sensible shared pieces.
- Comments explain why, not what.

### Weaknesses

- `tasks.*` holds the domain model, tree operations, file format, disk I/O, input state and rendering.
- Todo saves are less safe than task dump saves: they aren't atomic, and a failed load doesn't block them.
- Input state is tracked in several places that must agree.
- There are no tests, compiler warnings or default build type.

### What the priority feature shows

The feature itself is sound. Priority is independent of status, survives completion, and doesn't shift the layout.

It is also a good measure of the duplication. One boolean needed parallel changes in `tasks` and `dump` for the field, key handler, title colour, edge, fill, file marker, loading and saving. The status bar and help each needed two entries as well. This raises the value of the shared list component (R2) and adds one bug (B7).

## 2. Issues identified

### Bugs

**B1. A failed save or load can destroy `todo.txt` (high)**

- **Non-atomic save:** `writeToFile` (`tasks.cpp:919`) truncates `todo.txt` and then writes. A full disk or a crash mid-write destroys the old file. `DumpView::save` (`dump.cpp:200`) and `writePrivateFile` (`google.cpp:58`) both write a temporary file and rename it.
- **Failed loads aren't remembered:** `q` and `w` save even if loading failed, so an unreadable but writable file is replaced with an empty list. `DumpView::_isLoaded` prevents this for the dump. The load error can also be replaced at startup by a later dump or Google message.

Todos only save on `w` and `q`, while the dump saves after every change. This is intended (see Decisions), so unsaved todo edits are lost on Ctrl+C or when the terminal closes.

**B2. "Go to date" doesn't fetch the new month until the next key press (high)**

- FTXUI queues `on_enter` as a later task (`external/ftxui/src/ftxui/component/input.cpp:473`).
- `googleSync.update()` (`main.cpp:190`) therefore runs before `goToDate()` changes the day.
- `Custom` events return early in `main.cpp:117`, so they don't trigger it either.

**B3. Pasting several lines into the dump merges them into one item (medium)**

- This has the same cause as B2. FTXUI queues the whole paste as key events, and the submit callbacks run after all of them.
- `a⏎b⏎c⏎` becomes one item, `abc`. This matters because the dump input stays open specifically for adding several items.

**B4. `j` on an empty task list breaks the selection (medium)**

- `tasks.cpp:252` computes `min(0 + 1, -1)`, so `selectedIndex` becomes -1.
- If you then add a task, nothing is selected, and `x`, `p`, `e` and `d` do nothing until you press `j` or `k`.

**B5. An invalid date line can move later details to the wrong task (low, hand-edited files only)**

- The bad line loads as a child todo and becomes `lastTodo` (`tasks.cpp:892`).
- Any `@due`, `@priority` or note line after it attaches to that child, and the next save makes it permanent.

**B6. A missing `todo.txt` shows an error on first run (low)**

- The dump treats a missing file as empty.
- Paths are also relative (`../data/...`), so the app only works from a sibling folder such as `build/`.

**B7. The priority line needs an exact match, and differs between files (low, hand-edited files only)**

- `line == PRIORITY_LINE` (`tasks.cpp:865`, `dump.cpp:178`) fails on Windows line endings or a trailing space. The marker then loads as a separate task or item called `@priority`, and the priority is lost.
- The dump requires exactly one leading tab (`"\t@priority"`). The tasks accept any depth (`"@priority"`).

### Architecture

- **Circular design between `shared.hpp` and `tasks.hpp`.** `shared.hpp` includes `tasks.hpp`, which forward-declares `Mode`, `InputID`, `PanelID` and `AppState` to compensate. Anything that needs `Todo` also gets `TaskView` and FTXUI.
- **`TaskView` takes 9 constructor parameters** (`tasks.hpp:58`), mostly references into `AppState`. `CalendarView` takes 6, while `TimelineView` and `DumpView` take `AppState &`.
- **Input state is stored redundantly:**
  - `TaskView` has four booleans and an optional (`tasks.hpp:74-79`) for five mutually exclusive states.
  - `Mode` and `InputID` track the same thing again. The five task `InputID` values are written, but nothing ever checks for them.
  - `main.cpp:153` has to send every Escape to `tasks`, whichever panel is active, to reset those flags.
- **Dead code:** the Escape branch at `tasks.cpp:330` is unreachable, because `main` leaves Insert mode first. It would also save on Escape, while the status bar says "cancel".
- **Fragile panel lookup:** the loop at `main.cpp:143` reads out of bounds if `activePanel` and `isDumpShown` ever disagree. Only `goToPanel` keeps them in sync.

### UI duplication

| Pattern | Where |
|---|---|
| Selectable list with dashed box, gap logic and scrolling | `tasks.cpp:770-818`, `dump.cpp:51-95` (near copy) |
| Priority title colour, edge and fill, including the same comment | `tasks.cpp:690`, `tasks.cpp:784-790`, `dump.cpp:62-78` |
| Panel with side padding and active/inactive border | `tasks.cpp:229`, `dump.cpp:41`, `calendar.cpp:64`, `timeline.cpp:537` |
| Input with text, cursor, error, open flag and reset | 5 in `tasks`, 1 each in `calendar`, `timeline`, `dump` |
| Key hint styling | `statusbar.cpp:15`, `statusbar.cpp:107`, `tasks.cpp:203` |
| Faint empty-state text | `tasks.cpp:739`, `tasks.cpp:772`, `dump.cpp:53` |

The two priority implementations already differ in form: `tasks` has a `titleColor()` helper, while `dump` uses an inline expression.

**Layout knowledge also leaks between files:**

- `timeline.cpp:348` measures a hardcoded copy of the frame that `panel()` draws.
- `timeline.cpp:315` and `timeline.cpp:518` subtract its border and padding by hand.

Changing `panel()` would silently break both.

### C++ quality

- **Build setup:** `CMakeLists.txt` sets no C++ standard, warnings or default build type. The current build has empty flags, so it is unoptimised. Designated initialisers are C++20 and only work here as a GCC extension.
- **Missing returns:** `modeToString` (`shared.cpp:7`) and `TaskView::OnEvent` (`tasks.cpp:241`) can fall off the end of a non-void function. That is undefined behaviour if an enum value isn't handled.
- **`using namespace std` and `ftxui` in headers** affects every file that includes them.
- **Inconsistencies:**
  - Members are named both `_mode` and `selectedIndex` within one class.
  - The two `isBlank` functions differ on `\r`.
  - `line == "\n"` (`tasks.cpp:845`) can never be true after `getline`.
- **Stale pointer in `TimelineView::Selection`:** it is only compared, never dereferenced, so the risk is low. A reused address could match the wrong todo.
- **Tracked binary:** `main` is committed at the repo root even though `.gitignore` lists it.

### Performance

Nothing here is urgent at personal scale.

- **Calendar:** `dayCell` walks the whole todo tree for every day of the month, copying sessions for each date field (`calendar.cpp:132`). It also does this for finished todos before skipping them.
- **Notifications:** each one redraws the whole app at up to about 60 fps for 3–6 seconds (`notification.cpp:29`), which multiplies the calendar cost.
- **Task rows:** `selectedTodo()` rebuilds every row on each call, and `toggleOpen` calls it up to five times. This is a clarity problem more than a speed one.

## 3. Refactoring opportunities

**R1. `TextPrompt`.** It would own the text, cursor, placeholder, error and open state for one input.

- It should handle Enter itself and submit immediately, which fixes B2 and B3.
- It should also clear errors itself. A queued `on_change` could otherwise erase a new error.
- `TaskView` then needs one prompt and one `optional<EditTarget>`, and `InputID` can go.
- *Trade-off:* you take over a small part of FTXUI's input handling.

**R2. `listItem()` and `selectableList()`.** Priority makes these more valuable than before.

- `listItem(content, isDone, isPriority)` draws the edge, padding and fill. A shared `titleColor(isDone, isPriority)` sits beside it.
- `selectableList(items, selectedIndex, isActive)` handles the box, gaps and scrolling. Each item needs an optional element below it, for the "Subtasks" header.
- The open todo in the detail view has an edge but no fill, so the fill needs to be optional.
- *Trade-off:* callers still build their own row content, so this shares the frame and not the whole row.

**R3. `viewPanel(title, info, content, isActive)`.** A thin wrapper over `panel()` that adds padding and the active colour. Put the frame-size constants beside it for the timeline to use.

**R4. `keyHint()` and `emptyMessage()`.** Tiny helpers, worth adding while doing R2 and R3.

**R5. Split `tasks`** into the model (`Todo`, dates, tree operations), the file format, and the view. This breaks the include cycle and makes saving and loading testable.

**R6. Shared file helpers.**

- One `writeFileAtomically()` replaces three separate implementations. Keep the private-permissions option for Google files.
- One function each for reading a checkbox and recognising a marker such as `@priority`, ignoring trailing whitespace. This fixes B7 for both files.

**R7. Pass `AppState &` to every view.** This hides exact dependencies, but the current reference lists are long and two views already do it.

### What to leave alone

- **No view-model layer, event bus or generic view base class.** Four views don't justify them.
- **No merging of `Todo` and `DumpItem`.** They now share a title, a done state and priority, but `Todo` has three statuses, nesting, notes and dates. Share the drawing and parsing, not the type.
- **No priority levels or enum.** A boolean is right until you need more than on and off.
- **No shared block or card component.** Only the timeline draws blocks.
- **No central key-binding registry yet.** `p` had to be added in six places across handlers, hints and help, but they all match. Reconsider if they drift apart.

## 4. Proposed structure

```
src/
  main.cpp              wiring, layout, global keys
  app_state.*           AppState, Mode, PanelID, clock
  model/
    date.*              unchanged
    todo.*              Todo, statuses, date fields, tree operations
  storage/
    file.*              read, atomic write, checkbox and marker parsing
    todo_file.*         parse and write todos
  google/
    google.*  googlesync.*  process.*
  ui/
    theme.*             colours and icons only
    widgets.*           panel, viewPanel, listItem, selectableList, keyHint, emptyMessage
    text_prompt.*
    layout.*            panel sizes and frame constants
  views/
    tasks.*  dump.*  calendar.*  timeline.*  statusbar.*  notification.*
tests/                  dates, todo file round trip, tree operations
```

The dependency rule is that `model` and `storage` never include FTXUI. The folders are optional; the `tasks` split is what matters. `google.cpp` is long but coherent, so split it only when you next extend it.

## 5. Phased action plan

### Phase 1: protect data (high priority)

1. Set C++20, `-Wall -Wextra` and a default build type in CMake.
2. Make todo saves atomic, and block saving after a failed load (B1, R6).
3. Fix the `j` selection bug (B4).

*Done when:* a failed load or write can't replace a good `todo.txt`. Todos still save only on `w` and `q`.

### Phase 2: fix input handling (high priority)

4. Add `TextPrompt` with immediate submit (R1).
5. Move all eight inputs to it. Remove `InputID`, the `TaskView` flags and the dead Escape branch.

*Done when:* going to a date fetches its month straight away (B2), and pasting three lines into the dump adds three items (B3).

### Phase 3: split `tasks` (medium priority)

6. Write round-trip tests for the todo file, covering notes, priority, dates and nesting.
7. Split `tasks` into model, storage and view, and break the include cycle (R5).
8. Share checkbox and marker parsing, then fix the loading bugs (B5, B6, B7, R6).

*Done when:* the tests pass, and `Todo` can be used without FTXUI.

### Phase 4: share the UI (medium priority)

9. Extract `titleColor`, `listItem` and `selectableList`, and use them in the tasks and the dump (R2).
10. Extract `viewPanel`, `keyHint` and `emptyMessage` (R3, R4).
11. Replace the timeline's hand-measured frame sizes.
12. Pass `AppState &` consistently (R7).

*Done when:* the screens look the same as before, and priority styling exists in one place.

### Phase 5: clean up (low priority)

13. Compute the month's calendar entries once per render.
14. Expire notifications with a single timer instead of continuous redraws.
15. Resolve the data folder without depending on the current directory.
16. Remove `using namespace` from headers, unify naming, and untrack `main`.

### Order and dependencies

- Phases 1 and 2 fix behaviour and don't need the refactor.
- Phase 3 starts with tests, because it moves the code that reads and writes your data.
- Phase 4 is easier after phase 3, but doesn't strictly need it.
- Keep each numbered step as its own commit, so that behaviour changes and code moves stay separate.

## Decisions

1. **Todos don't autosave.** They keep saving only on `w` and `q`, and Ctrl+C still quits without saving.
2. **Priority isn't shown in the timeline.** It stays in the task and dump lists only.

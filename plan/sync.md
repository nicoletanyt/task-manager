# Sync todos between Mac and Linux through a Dropbox folder

Checked against commit `0e0e66f` ("added active panel and changed some keybinds").

## Context
Todos are opened through the hardcoded relative path `../data/todo.txt`, so there is no good way to share them between machines. The chosen solution is to keep the file in a Dropbox folder (the free plan is enough) and let Dropbox do the syncing. Git-based syncing was dropped as more complex than needed.

Dropbox alone isn't safe with the current app: it reads the file once at startup and rewrites all of it on save, so an app left open on one machine would silently overwrite newer edits from the other. The app therefore needs a check before saving.

## How it will behave
- The `TASK_MANAGER_FILE` environment variable sets the todo file. Without it, the current `../data/todo.txt` is used.
- On `w` or `q`, from either panel, the app checks whether the file changed since it was last loaded or saved:

| File changed on disk | Unsaved edits here | Result |
|---|---|---|
| No | Either | Saves as it does today |
| Yes | No | `w` reloads; `q` exits without writing |
| Yes | Yes | Asks: `r` reload, `o` overwrite, `esc` cancel |

- After `r` or `o`, the app exits if the prompt came from `q`, and stays open if it came from `w`.
- Whichever version is discarded by `r` or `o` is first written to `todo.backup.txt` next to the todo file, replacing the previous backup. If that fails, nothing is discarded.
- At startup, the app warns if Dropbox left a "conflicted copy" in the folder, which happens when both machines save while one is offline. Combining those is manual.

`r` and `o` are unused in the current keybinds, and only work while the prompt is open.

## Changes

### `src/shared.hpp`
- Add `bool isFileChangedOpen = false;` to `AppState`, next to `isHelpOpen`. This follows how the help popup works, so no new `Mode` is needed and the `Mode` switches stay as they are.

### `src/tasks.hpp` / `src/tasks.cpp`
- Remember two texts after each load or save: the file's exact contents, to detect changes on disk, and the todos as `writeTodos` writes them, to detect unsaved edits. Comparing contents avoids relying on file times, which syncing can alter.
- Add public methods to `TaskView`:
  - `save()`: implements the table and returns `Saved`, `ChangedOnDisk` (no unsaved edits), `Conflict` or `Failed`.
  - `reload()` and `overwrite()`: resolve the change, writing the backup first when edits would be discarded.
- Make `loadFromFile` safe to call again. It currently appends to `_todos`, so clear that first. Also clear `_detailViews`, set `_isDetailOpen` to false and clamp `selectedIndex`, since saved positions may no longer match.
- Treat a missing file as an empty first run, but show its path in the banner so a wrong path is noticeable. If the file appears later, the save check catches it. If it exists but can't be read, block saving.
- Remove the `w` branch from `TaskView::OnEvent`, since `main.cpp` will handle it.
- Return `shared_ptr<TaskView>` from `CreateTaskView`, so that `main.cpp` can call the new methods.
- Reuse `writeTodos` and `writeToFile`. The file format is unchanged.

### `src/main.cpp`
- Read `TASK_MANAGER_FILE` for `state.filename`.
- Replace the separate `q` and `w` branches with one save function that takes whether to quit afterwards. A failed save keeps the app open, with the current Ctrl+C message for `q`.
- Handle the open prompt right after the `CtrlC` check, the same way as `isHelpOpen`: only `r`, `o` and `esc` do anything.
- Draw the prompt centered in the existing `dbox`, next to `help`.
- `active` needs an explicit `Component` conversion, since `calendar` and `tasks` will have different types.

### `src/statusbar.hpp` / `src/statusbar.cpp`
- Add the prompt's element beside `keyHelp()`, built from `panel(...)`, `keyGroup` and `clear_under`, so it matches the help popup and theme.
- While it is open, show only `r`, `o` and `esc` as hints in the status bar.
- `w` and `q` keep their help text.

### Repo files
- Add `README.md` with the setup below.
- `.gitignore` already has `data/`, but `data/todo.txt` is still tracked, so run `git rm --cached data/todo.txt`. The local file stays in place, but pulling that commit elsewhere deletes the file there, or is blocked if it has local edits. Old versions remain in the repo's history.

No changes are needed in `calendar.*`, `notification.*`, `theme.*`, `date.*` or `CMakeLists.txt`.

## Setup (done by you)
1. Install Dropbox on both machines and sign in to the same account.
2. On Linux, copy the current `data/todo.txt`, including its uncommitted edits, to `~/Dropbox/task-manager/todo.txt`. Claude can do this once Dropbox is installed.
3. On both machines, add this to the shell profile (`~/.bashrc` on Linux, `~/.zshrc` on Mac), adjusting it if Dropbox is elsewhere:
   `export TASK_MANAGER_FILE="$HOME/Dropbox/task-manager/todo.txt"`
4. On the Mac, mark the folder as available offline in Dropbox, and build the app. The icons need a Nerd Font in the terminal.

Let Dropbox finish syncing before switching machines.

## Verification
Build with `cmake --build build`, then run the app against a scratch file, changing it externally to imitate Dropbox:
- Variable set and unset; missing and unreadable files.
- Every row of the table, with both `w` and `q`, from both panels.
- `r`, `o` and `esc`, checking the todo file and backup contents each time, and that a failed backup discards nothing.
- Other keys do nothing while the prompt is open, except Ctrl+C.
- Saving twice in a row doesn't trigger a false prompt.
- Reload while in the detail view: no crash, valid selection, and the status bar shows `]` open again.
- Typing `w`, `q`, `r` or `o` into an input still types the letter.
- Conflicted copy warning appears at startup.

The real Dropbox sync and the Mac build need checking on your machines.

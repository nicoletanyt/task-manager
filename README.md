# Task manager

A terminal app for todos, with a calendar. Press `?` in the app for the keys.

## Build and run

```sh
git submodule update --init
cmake -S . -B build
cmake --build build
cd build && ./main
```

The icons need a [Nerd Font](https://www.nerdfonts.com/) in the terminal.

## Where todos are saved

In the file that `TASK_MANAGER_FILE` is set to, or else in `../data/todo.txt`,
relative to where the app is started. The folder has to exist already.

## Sync between computers

Keep the file in a folder that is synced, such as with Dropbox:

1. Install Dropbox on each computer, with the same account.
2. Create the folder `~/Dropbox/task-manager`, and copy your existing
   `todo.txt` into it.
3. On each computer, add this to `~/.bashrc` (Linux) or `~/.zshrc` (Mac), and
   change the path if Dropbox is somewhere else:

   ```sh
   export TASK_MANAGER_FILE="$HOME/Dropbox/task-manager/todo.txt"
   ```

4. On a Mac, make the folder available offline in Dropbox.

Let Dropbox finish syncing before you switch computers.

If the file changed while the app was open, saving loads the newer todos. If you
have unsaved changes too, it asks which version to keep, and puts the other one
in `todo.backup.txt` next to the file. Only the latest backup is kept.

If both computers save while one is offline, Dropbox makes a "conflicted copy"
of the file. The app warns about it when it starts, until you have moved what
you need out of the copy and deleted it.

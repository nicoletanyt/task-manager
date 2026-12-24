# UI plan

A btop-inspired redesign for the calendar and todo app. Based on reading the source at `16e187d`; the app was not run, so check visual claims on screen.

## Decisions

- **Palette:** Kanagawa Dragon.
- **Spacing:** one blank line between tasks, halfway between the original and the compact rows first planned.
- **Selection:** keep the dashed box. It is drawn on the blank lines around the task, so nothing moves.
- **Calendar grid:** keep the original boxed days, with dots on the bottom border. An unboxed grid was tried and rejected as too cramped.
- **Layout:** always two equal columns, calendar and tasks. The detail view replaces the list inside the tasks panel.

## Assessment

The features are ahead of the visuals. Dates, the agenda and the detail view are useful, but each added its own styling to a UI without shared rules.

1. **Borders are in the wrong places.** Every calendar day has a box, while the panels have none.
2. **Colour is overloaded.** There are now nine colours. Red means "today" and "error", but overdue tasks aren't red.
3. **Space goes to padding.** A plain task takes 3 lines. One with a note and dates takes at least 5.

The notification style (rounded frame, title in the border) is the best part, and the redesign extends it to every panel.

## Issues

### Broken or misleading

FTXUI lets the innermost colour win, which causes the first two.

| # | Issue | Where |
|---|---|---|
| 1 | An invalid calendar date never turns red; the input's own background covers it | `calendar.cpp:93` |
| 2 | Jumping to today's date hides the "today" colour | `calendar.cpp:168-174` |
| 3 | Overdue tasks change their label but keep the normal due colour | `tasks.cpp:475-505` |
| 4 | After a jump, `t` moves the agenda to today but the old day stays highlighted | `calendar.cpp:118-122` |
| 5 | A successful date jump stays in Insert mode, so `h` `j` `k` `l` seem dead | `calendar.hpp:25` |
| 6 | Active inputs turn black, which is nearly invisible on your background; placeholders look like typed text | `shared.cpp:18-22` |
| 7 | Task dates accept `fri` or `26` for 2026. The calendar rejects `fri` and reads `26` as the year 26 | `calendar.cpp:50-88` |

### Layout

| # | Issue | Where |
|---|---|---|
| 8 | Tasks are fixed at 100 columns. The calendar is squashed below about 131 columns and gone at about 101 | `main.cpp:42` |
| 9 | Opening a detail replaces the task list, so you lose your place | `tasks.cpp:139-151` |
| 10 | The calendar is 12 to 18 lines tall depending on the month, which moves the agenda | `calendar.cpp:151-205` |
| 11 | In a 24-line terminal, a 6-week month leaves no room for the agenda. A long agenda is cut off and can't scroll | `calendar.cpp:208-225` |
| 12 | The agenda disappears on empty days, so "nothing planned" looks like a missing feature | `calendar.cpp:210` |
| 13 | Notifications cover the first task | `notification.cpp:41` |

### Hierarchy

| # | Issue | Where |
|---|---|---|
| 14 | Every date is written out under each task, burying the titles | `tasks.cpp:577-582` |
| 15 | A heavy dashed box marks the selection, and wraps the whole detail section | `tasks.cpp:589-592` |
| 16 | `●`/`○` means "expanded" in the list but "has a date" in the calendar | `tasks.cpp:563`, `calendar.cpp:183` |
| 17 | Todo and doing differ by one character | `tasks.cpp:16-25` |
| 18 | Inputs open in different places: some at the bottom, some below the item | `tasks.cpp:600-617` |
| 19 | About 20 keys, with only one hint on screen | all views |
| 20 | Inputs are cramped: `inputFocusStyle` replaces the `Spacious()` style, so its padding is lost | `tasks.cpp:83-127`, `shared.cpp:15-25` |
| 21 | Inputs are inconsistent: search is always visible, only dates have a label, and errors and Enter work differently in each | `calendar.cpp:90-99`, `tasks.cpp:600-617` |

### Behaviour bugs

- A subtask added to a collapsed task stays hidden.
- Enter on an empty input creates a blank task.

## Design system

### Colours

Fixed RGB. The background stays unpainted, so terminal transparency still works. Contrast is against `#181616`.

| Token | Hex | Contrast | Use |
|---|---|---|---|
| `text` | `#c5c9c5` | 10.8 | Titles, dates |
| `muted` | `#a6a69c` | 7.3 | Notes, counts, weekday labels |
| `faint` | `#7a8382` | 4.6 | Done tasks, placeholders, "none" |
| `border` | `#625e5a` | 2.8 | Frames, rules, days outside the month |
| `accent` | `#8ba4b0` | 6.9 | Today, active panel, Insert mode |
| `key` / `doing` | `#c4b28a` | 8.7 | Shortcut keys, doing status |
| `success` | `#8a9a7b` | 6.0 | Done tick, success notice |
| `error` | `#e46876` | 5.6 | Errors and overdue only |
| `assigned` | `#938aa9` | 5.5 | Assigned dates |
| `target` | `#7aa89f` | 6.8 | Target dates |
| `due` | `#ffa066` | 9.0 | Due dates |
| `selection` | `#2d4f67` | fill | Chosen date |

On a `selection` fill, all text uses `text`; the other colours are too faint there. Date colours always come with a word, except calendar dots, which the agenda explains.

### Spacing and borders

- **0:** between panels.
- **1:** between tasks, and left and right inside panels and the selection box.
- **2:** indent per subtask level, and between key hints.
- Rounded borders on panels and notifications. Calendar days keep light boxes in `border`.
- Titles sit in the frame: name on the left, live info on the right.
- One separator style: a light rule in `border`. Inputs use the same rule in `accent`.

### States

| State | Look |
|---|---|
| Panel receiving keys | `accent` frame |
| Selected task | Dashed box, bold title |
| Todo / doing / done | `○` / `◐` / `✓`; done titles are `faint` |
| Has subtasks | `▸` or `▾` before the status, `done/total` on the right |
| Overdue | "overdue" and its date in `error` |
| Today | `accent` fill, dark bold number |
| Chosen date | `selection` fill; if it is today, only today's fill |
| Day with tasks | One `●` on the box's bottom border for each kind of date |
| Input, active | `accent` rules above and below, `❯` prompt, `faint` placeholder |
| Input, invalid | Rules and text in `error`, with the reason on the line below |

The file format keeps `[ ]`, `[~]` and `[x]`.

### Icons

Nerd Font icons for dates and notes only, in the colours above.

| Meaning | Icon | Code |
|---|---|---|
| Assigned |  | `U+F073` |
| Target |  | `U+F140` |
| Due |  | `U+F024` |
| Overdue |  | `U+F071` |
| Note |  | `U+F249` |

- The task list shows the icon instead of the word. The detail view, agenda and help show both.
- Calendar days keep their dots, because the boxes are too narrow for icons.
- No icons on panel titles, input labels, notifications or the status bar, which already have words.
- No emoji: they take two columns and ignore the app's colours.

### Inputs

One shared input for every field, modelled on Claude Code's prompt: a rule above and below, open sides and a `❯` prompt. The label sits in the top rule. There is no background fill.

At the bottom of its panel, here while editing a title:

```
│ ┏╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍┓ │
│ ╏   ○ asdf                                 ╏ │
│ ┗╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍┛ │
│                                              │
│ ── title ─────────────────────────────────── │
│ ❯ asdf▏                                      │
│ ──────────────────────────────────────────── │
```

**Invalid value:**

```
│ ── due ───────────────────────────────────── │
│ ❯ 32/12▏                                     │
│ ──────────────────────────────────────────── │
│   Not a date. Try 30/12 or fri               │
```

- **Position:** always at the bottom of the panel, for every input. The task being edited stays selected and visible above it.
- **Spacing:** 1 blank line above inputs at the bottom of a panel. Text starts 2 columns after the prompt's left edge.
- **Visibility:** shown only while typing.
- **Keys:** Enter saves and returns to Normal. An invalid value keeps the input open. Esc cancels and clears the draft.
- **Blank values:** a blank title, task or subtask is not saved. A blank note or date clears the field.
- **Short panels:** drop the blank line first, then the bottom rule. The prompt and label always stay.

## Mockup

The tasks panel. The calendar is an equal panel on its left.

```
╭─┐tasks┌───────────────────────────────────────┐1/7 done┌─╮
│ ┏╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍┓ │
│ ╏ ▸ ◐ ok what                       1/2  due Wed 30/12 ╏ │
│ ╏     daf                                              ╏ │
│ ┗╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍╍┛ │
│   ▸ ○ sleep                                        0/1   │
│                                                          │
│     ○ late                           overdue Tue 01/12   │
│                                                          │
│     ○ asdf                                               │
╰──────────────────────────────────────────────────────────╯
```

## Behaviour

- **Detail:** `]` opens it or goes deeper, and `[` goes back.
- **Dates in the list:** one per task. Due first, then target, then next assigned. Done tasks show none. The detail shows them all.
- **Calendar:** four to six rows of boxes, depending on the month. The rest of the panel is the agenda. Its first line gives the day and how many tasks are planned, so it still helps when the list below doesn't fit.
- **Go to date:** the input appears after `g` and accepts the same formats as task dates.
- **Editing:** follows the shared input above. Nothing in the list moves.
- **Status bar:** the full width, below both panels, with a blank line under it. It shows the keys that fit, always including `?` and `q`.
- **Notifications:** bottom right, and hidden while typing because the inputs are there too.
- **Narrow windows:** below 110 columns, dates in the list leave out the weekday.

## Build order

1. **Theme and shared input:** done. Fixes 1-3, 6, 20.
2. **Calendar:** done. Fixes 4, 5, 7, 11, 12. Issue 10 stays, because the boxed grid's height depends on the month.
3. **Tasks and two-column layout:** done. Fixes 8, 14-18, 21 and the behaviour bugs. Issue 9 stays by choice.
4. **Status bar:** done. Mode, contextual keys and `?` help. Move notifications to the bottom right. Fixes 13, 19.

**Dropped:** the separate detail column. The density setting was dropped too, since one spacing replaces both.

**Trade-off:** the divider can no longer be dragged.

## Testing

- Back up `data/todo.txt` first, because `q` saves.
- Sizes: 80×24, 100×30 and 160×45, and while resizing.
- Months: February 2027 (4 weeks), December 2026 (5), August 2026 (6). Days must line up with their weekday.
- Dates: invalid, today, another day, an overdue task, several on one day.
- Inputs: all six fields look and behave the same, including when blank, invalid, cancelled, too long, or in a short panel.
- Tasks: empty list, long list, long title, 3 levels deep, detail inside detail.
- Saving without edits leaves `data/todo.txt` unchanged.

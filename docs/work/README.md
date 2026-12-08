# Work board: one file per job

Several AI sessions work on this repository at the same time. Every job
registers itself with one small file in this folder, so two jobs never edit
the same line and pull requests do not conflict over the board.

Only the job chat starts jobs, and the job file plus a draft pull request come first, within minutes. Rules: `CLAUDE.md`, "Before you start".

## The job file

- Name: `docs/work/<job>.md`, where `<job>` is the branch name with `/`
  replaced by `-` (branch `feat/camera-keys` gives `feat-camera-keys.md`).
- The header at the top has a fixed format that `tools/work.py` reads. It ends
  at the first empty line after the list or at the first `##` heading.
- After the header comes free text under `## What`.

| Line | Meaning |
|---|---|
| `Branch:` | The branch name, exactly as in git |
| `Status:` | `active` while the job runs, `done` in its last commit |
| `Pull request:` | `#<number>` (or `pending` until the pull request exists) |
| `Files:` | followed by one `- path` per line: the files the job expects to change |

In `Files:` a line is a path or a pattern. `*` and `?` stay inside one
folder, `**` crosses folders, a path ending in `/` means everything below it.
So `src/foo.*` covers `src/foo.cpp` and `src/foo.h`.

### Template

```
Branch: feat/example
Status: active
Pull request: pending
Files:
- src/example.*
- tests/example/**
- docs/EXAMPLE.md

## What

One or two sentences: what the job does and why.

## Wishes

| 2026-12-08 | owner | The wish | What the user gains | Running: pull request pending | - |
```

You do not list your own job file. Do not list `docs/work/` for a normal job.

### Wish rows (`## Wishes`)

A job does not edit `docs/packages/WISHES.md` in its own pull request: that file was the cause of
51 of the 75 updates from main between 5 and 8 December 2026, and every update costs a full CI run.
Instead it writes the rows it adds or changes, exactly as they shall stand in `WISHES.md` (one row per
line, starting with the date), under `## Wishes` at the end of its job file:

```
## Wishes

| 2026-12-08 | owner | The wish in the owner's words | What the user gains | Done: what was done (pull request 830) | [WP-08](../packages/WP-08-script-test-cli.md) |
```

A row whose date, source and wish match a row in `WISHES.md` replaces it (a status change); any other
row is added at the top of the table. `work.py archive` folds the rows of every job file it moves
into `WISHES.md`, so they reach `main` with the first commit of the next job, without a pull request
of their own. Two jobs that start at the same time fold the same rows the same way, so they do not
conflict. `python3 tools/work.py wishes` shows the rows that still wait in job files.

## Before a job starts

`python3 tools/work.py preflight PATH...` takes the files the new job will claim and fails when an
active job, or a job whose pull request is still open, claims one of them. The shared list files
(`STATUS.md`, `WISHES.md`, `PARKED.md`, `next-beta.md`) never count as a conflict; it notes them.
`python3 tools/work.py capacity` prints how many jobs may run now (`CLAUDE.md`, "Parallel jobs").
`python3 tools/work.py gitslot -- git push -u origin BRANCH` runs a git network command while
holding one of two slots, so at most two clones, fetches or pushes run at once in one session.

## The script

`python3 tools/work.py list` shows all jobs: the job files in your checkout
and the job files on the branches of open pull requests (needs the `gh`
command; without it only local files are shown).

`python3 tools/work.py check` checks two things:

- It fails (exit code 1) and names both jobs and the paths when two active
  jobs claim overlapping files. Done jobs are ignored.
- It warns (but does not fail) when your branch changes files that your job
  file does not list. Fix it by adding the file to `Files:`, and run `check`
  again: another job may already have claimed it.

`python3 tools/work.py archive` moves (with `git mv`) every job file in this folder that says `Status: done` and whose pull request is merged (asked from GitHub) into `docs/work/archive/`. A file that still says `Pull request: pending` gets the merged pull request of its branch, asked from GitHub; a number GitHub does not know is left, with the reason. The nightly report lists done job files that are still here. `--dry-run` only prints what would move. Every job runs it in its first commit (`CLAUDE.md`, "Before you start", step 6); the moved files need no line in `Files:`, because `check` does not ask for files in `docs/work/archive/`.

Options: `--no-remote` (do not ask GitHub), `--mine` (only fail for overlaps
with the current branch's job; the pull request check uses this).

A pull request check named `work-board` runs the same command. It is not a
required check: it shows red as a warning, it does not block a merge.

## History

`HISTORY.md` lists the jobs from before this format. It is not edited any
more. Merged pull requests are the history from now on. Job files of finished
jobs whose pull request is merged are moved to `docs/work/archive/` (since 22 November 2026, with `archive` above); `tools/work.py` only reads this folder, not the archive.

# ✅ TaskFlow — a tiny task manager in C

TaskFlow is a fast, dependency-free command-line task manager written in
plain C. It keeps your tasks in a readable text file, sorts what matters
most to the top, and gets out of your way.

Built to practise the parts of C that make real programs work: structs,
dynamic memory, file handling, string parsing, and sorting.

## Features

- 📝 Add tasks with a **priority** (low / medium / high) and a **due date**
- 🔝 Smart listing — open tasks first, then highest priority, then earliest due date
- ✔️ Mark tasks done, reopen them, or delete them
- 🔍 Search tasks by keyword (case-insensitive)
- 📊 Quick stats: total, open, done, and high-priority tasks
- 💾 Safe saving — data is written to a temporary file and renamed, so a
  crash mid-save can't corrupt your task list
- 🪶 No dependencies beyond a C compiler and the standard library

## Build

```sh
make
```

Or compile it directly:

```sh
cc -std=c11 -Wall -Wextra -O2 -o taskflow main.c
```

## Usage

```sh
./taskflow add "Finish C homework" --priority high --due 2026-12-31
./taskflow add "Water the plants"
./taskflow list
```

```text
  [ ] #1    HIGH  due 2026-12-31  Finish C homework
  [ ] #2    MED   due -           Water the plants
```

```sh
./taskflow done 1        # mark task 1 as completed
./taskflow list --all    # include completed tasks
./taskflow search plants # find tasks by keyword
./taskflow stats         # see your progress
./taskflow delete 2      # remove a task
./taskflow help          # full command list
```

## Where tasks are stored

Tasks live in `.taskflow.txt` in the current directory, one task per line.
Set the `TASKFLOW_FILE` environment variable to store them somewhere else:

```sh
TASKFLOW_FILE=~/tasks.txt ./taskflow list
```

## Tests

```sh
make test
```

This builds the program and runs a small end-to-end check of adding,
listing, completing, searching, and deleting tasks.

## What I learned building this

- Growing an array with `realloc` and keeping ownership clear
- Parsing structured text safely with `strtok_r`
- Sorting with `qsort` and a custom comparator
- Writing files atomically with a temporary file + `rename`
- Handling edge cases: empty lists, bad dates, unknown IDs, damaged lines

## Roadmap

- [ ] Edit a task's title, priority, or due date
- [ ] Filter by priority or due date
- [ ] Colour output for high-priority tasks
- [ ] Recurring tasks

## License

MIT — see [LICENSE](LICENSE).

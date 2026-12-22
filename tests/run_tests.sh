#!/bin/sh
# End-to-end smoke test for TaskFlow. Run from the project root: make test
set -eu

TMPDIR_TEST="$(mktemp -d)"
trap 'rm -rf "$TMPDIR_TEST"' EXIT
export TASKFLOW_FILE="$TMPDIR_TEST/tasks.txt"

fail() {
    echo "FAIL: $1" >&2
    exit 1
}

./taskflow add "Finish C homework" --priority high --due 2026-12-31 >/dev/null
./taskflow add "Water the plants" >/dev/null

# High-priority task should be listed first.
FIRST="$(./taskflow list | head -n 1)"
case "$FIRST" in
    *"Finish C homework"*) ;;
    *) fail "expected high-priority task first, got: $FIRST" ;;
esac

./taskflow done 1 >/dev/null
./taskflow list | grep -q "Water the plants" || fail "open task missing"
if ./taskflow list | grep -q "Finish C homework"; then
    fail "completed task should be hidden without --all"
fi
./taskflow list --all | grep -q "\[x\].*Finish C homework" \
    || fail "completed task missing from --all"

./taskflow search PLANTS | grep -q "Water the plants" \
    || fail "case-insensitive search failed"

./taskflow stats | grep -q "2 total, 1 open, 1 done" \
    || fail "stats are wrong"

./taskflow delete 2 >/dev/null
./taskflow stats | grep -q "1 total" || fail "delete failed"

if ./taskflow add "Bad date" --due 31-12-2026 2>/dev/null; then
    fail "invalid due date was accepted"
fi
if ./taskflow done 999 2>/dev/null; then
    fail "unknown task id was accepted"
fi

echo "All TaskFlow tests passed."

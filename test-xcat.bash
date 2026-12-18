#!/bin/bash
# xcat_test.sh — guided manual test harness
# xcat OK (exit 0) → continue; xcat Cancel (exit 1) → quit

PASS_TOTAL=0

run_test() {
    local n=$((++PASS_TOTAL))
    local desc="$1"
    shift
    echo ""
    echo "=== Test $n: $desc ==="
    echo "  $*"
    echo ""

    eval "$@"
    local rc=$?

    case $rc in
        0) : ;;                          # OK → continue
        1) echo "Cancelled. Aborting."; exit 0 ;;
        *) echo "Error (exit $rc). Aborting."; exit $rc ;;
    esac
}

# --- headless tests ---
# Pattern: run the headless transform, pipe result into GUI xcat for visual check.
# User sees the output in the editor, clicks OK if it looks right.

run_test "headless passthrough" \
    "echo 'hello' | xcat --headless | xcat >/dev/null"

run_test "-n line numbers" \
    "echo 'hi' | xcat --headless -n | xcat >/dev/null"

run_test "-s squeeze blank" \
    "printf 'a\n\n\n\nb\n' | xcat --headless -s | xcat >/dev/null"

run_test "-e show ends" \
    "echo 'hi' | xcat --headless -e | xcat >/dev/null"

run_test "-t show tabs" \
    "printf 'a\tb\n' | xcat --headless -t | xcat >/dev/null"

run_test "device refused (expect error)" \
    "xcat --headless /dev/zero 2>&1 | xcat >/dev/null"

run_test "-o write to file" \
    "echo 'data' | xcat --headless -o /tmp/xcat-test-out && cat /tmp/xcat-test-out | xcat >/dev/null"

# --- GUI tests ---
# The command IS xcat. User interacts with the window, clicks OK or Cancel.

run_test "open editor, type, accept" \
    "echo 'start' | xcat >/dev/null"

run_test "cancel via Esc (should abort script)" \
    "echo 'x' | xcat >/dev/null"

run_test "undo" \
    "xcat >/dev/null"

run_test "pipe command" \
    "printf 'hello world\n' | xcat >/dev/null"

# --- summary (only reached if user never cancelled) ---
echo ""
echo "========================="
echo "All $PASS_TOTAL tests completed."
echo "========================="   
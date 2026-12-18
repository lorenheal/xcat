#!/bin/bash
# xcat_test.sh — guided manual test harness

PASS=0
FAIL=0
SKIP=0

# each test: description, then a block of setup + expected action
run_test() {
    n=$((++PASS_TOTAL))
    echo ""
    echo "=== Test $n: $1 ==="
    echo "$2"
	$2
    echo ""
    printf "  [P]ass  [F]ail  [S]kip  [Q]uit: "
    read -r r
    case "$r" in
        P|p) PASS=$((PASS+1)) ;;
        F|f) FAIL=$((FAIL+1)); printf "  Note: "; read -r note; echo "  → $note" ;;
        S|s) SKIP=$((SKIP+1)) ;;
        Q|q) echo "Aborted."; exit 0 ;;
    esac
}

# --- automated (headless) ---
run_test "headless passthrough" \
    "echo 'hello' | xcat --headless  →  expect: hello"

run_test "-n line numbers" \
    "echo 'hi' | xcat --headless -n  →  expect: right-justified 1 + tab + hi"

run_test "-s squeeze blank" \
    "printf 'a\n\n\nb\n' | xcat --headless -s  →  expect: a, one blank, b"

run_test "device refused" \
    "xcat --headless /dev/zero  →  expect: error message, exit 2"

run_test "-o atomic write" \
    "echo 'data' | xcat --headless -o /tmp/xcat-test-out; cat /tmp/xcat-test-out  →  expect: data"

# --- manual (GUI) ---
run_test "open editor, type, accept" \
    "Run: echo 'start' | xcat
     1. Window opens with 'start' in buffer
     2. Type ' world' after 'start'
     3. Press Ctrl+Enter
     4. Shell prompt returns; stdout shows 'start world'"

run_test "cancel via Esc" \
    "Run: echo 'x' | xcat
     1. Window opens
     2. Press Esc
     3. Tty shows 'xcat: cancelled'; exit code is 1"

run_test "undo" \
    "Run: xcat
     1. Type 'abc', press Ctrl+Z, type 'd'
     2. Accept → expect: 'abc' (the 'd' was undone by re-undo? or 'abcd'?)
     Note any discrepancy."

# --- summary ---
echo ""
echo "========================="
echo "Pass: $PASS  Fail: $FAIL  Skip: $SKIP  Total: $PASS_TOTAL"
echo "========================="   

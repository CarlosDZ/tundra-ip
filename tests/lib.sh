set -u

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN=$ROOT/build/test/tundra-ip
WORK=$(mktemp -d /tmp/tip-test.XXXXXX)
OUT=$WORK/out
ERR=$WORK/err
STATUS=$WORK/status
WRAP=

PASS=0
FAIL=0
RUN_EXIT=

ok() {
	PASS=$((PASS + 1))
	printf 'ok - %s\n' "$1"
}

not_ok() {
	FAIL=$((FAIL + 1))
	printf 'not ok - %s\n' "$1"
}

check() {
	desc=$1
	shift
	if "$@" >/dev/null 2>&1; then
		ok "$desc"
	else
		not_ok "$desc"
	fi
}

dump() {
	sed 's/^/#   out: /' "$OUT"
	sed 's/^/#   err: /' "$ERR"
}

exec_run() {
	"$@" >"$OUT" 2>"$ERR"
	RUN_EXIT=$?
	if [ "$RUN_EXIT" -ge 128 ]; then
		not_ok "killed by a signal (exit $RUN_EXIT): $*"
		dump
	fi
}

run() {
	exec_run $WRAP "$BIN" "$@"
}

expect_exit() {
	if [ "$RUN_EXIT" = "$1" ]; then
		ok "$2"
	else
		not_ok "$2 (exit $RUN_EXIT)"
		dump
	fi
}

expect_out() {
	if grep -q -- "$1" "$OUT"; then
		ok "$2"
	else
		not_ok "$2"
		dump
	fi
}

expect_err() {
	if grep -q -- "$1" "$ERR"; then
		ok "$2"
	else
		not_ok "$2"
		dump
	fi
}

hold() {
	[ -p "$WORK/hold" ] || mkfifo "$WORK/hold"
	exec 9<>"$WORK/hold"
	dd if=/dev/zero of="$WORK/hold" bs=4096 oflag=nonblock 2>/dev/null
	"$@" >&9 2>"$ERR" &
	hold_pid=$!
	n=30
	while [ "$n" -gt 0 ]; do
		grep -q '^Seccomp:[[:space:]]*2$' "/proc/$hold_pid/status" 2>/dev/null && break
		sleep 0.1
		n=$((n - 1))
	done
	cat "/proc/$hold_pid/status" >"$STATUS" 2>/dev/null
	kill "$hold_pid" 2>/dev/null
	wait "$hold_pid" 2>/dev/null
	exec 9<&-
	rm -f "$WORK/hold"
}

status_has() {
	grep -q "^$1:[[:space:]]*$2\$" "$STATUS"
}

summary() {
	printf '# %d passed, %d failed\n' "$PASS" "$FAIL"
	[ "$FAIL" -eq 0 ]
}

. "$(dirname "$0")/../lib.sh"
trap 'rm -rf "$WORK"' EXIT

NONE=0000000000000000
NET_ADMIN=0000000000001000

for cmd in "link show" "link show --verbose" "addr show" "addr show --verbose" \
	"route show" "route show --verbose --local" "route show table all" \
	"rule show" "status" "status --verbose --local" "--help" "addr --help" \
	"--version"; do
	run $cmd
	expect_exit 0 "read: $cmd"
done

run addr del 192.0.2.1/32 on lo
expect_exit 1 "a refused write exits with 1"
expect_err "^netlink: " "a refused write reports the netlink error"
run link up nosuch0
expect_exit 1 "a missing interface exits with 1"
run route show table nosuch
expect_exit 2 "an unknown table exits with 2"
run nosuch
expect_exit 2 "an unknown command exits with 2"

if command -v script >/dev/null; then
	exec_run script -qec "$BIN status --verbose" /dev/null
	expect_exit 0 "read: status on a terminal"
fi

hold "$BIN" link show
check "the seccomp filter is loaded" status_has Seccomp 2
check "no_new_privs is set" status_has NoNewPrivs 1
check "no inheritable capabilities" status_has CapInh $NONE
check "no ambient capabilities" status_has CapAmb $NONE
if [ "$(id -u)" -eq 0 ]; then
	check "root keeps only NET_ADMIN" status_has CapPrm $NET_ADMIN
else
	check "a plain user holds no capabilities" status_has CapPrm $NONE
fi
summary

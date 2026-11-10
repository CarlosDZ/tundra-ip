. "$(dirname "$0")/lib.sh"

CAPBIN=$ROOT/build/test/tundra-ip-cap
TUID=$(stat -c %u "$ROOT")
TGID=$(stat -c %g "$ROOT")
if [ "$TUID" -eq 0 ]; then
	TUID=65534
	TGID=65534
fi

AS_USER="$WRAP setpriv --reuid $TUID --regid $TGID --clear-groups"

as_user() {
	$AS_USER "$@"
}

setup
in_ns ip link set "$IF" up

hold $WRAP "$BIN" link show
check "root: the seccomp filter is loaded" status_has Seccomp 2
check "root: no_new_privs is set" status_has NoNewPrivs 1
check "root: only NET_ADMIN is permitted" status_has CapPrm $NET_ADMIN
check "root: only NET_ADMIN is effective" status_has CapEff $NET_ADMIN
check "root: nothing is inheritable" status_has CapInh $NONE
check "root: nothing is ambient" status_has CapAmb $NONE

cp "$BIN" "$CAPBIN"
check "the test binary is marked +ei" setcap cap_net_admin+ei "$CAPBIN"
if findmnt -no OPTIONS -T "$CAPBIN" | grep -qw nosuid; then
	not_ok "the build directory honours file capabilities (mounted nosuid)"
	summary
	exit
fi

exec_run as_user --inh-caps +net_admin "$CAPBIN" addr add "$NET.2/24" on "$IF"
expect_exit 0 "inheritable: a write works without root"
check "inheritable: the address is set" has_addr "$NET.2/24"
hold $AS_USER --inh-caps +net_admin "$CAPBIN" link show
check "inheritable: runs as uid $TUID" status_has Uid "$TUID[[:space:]]*$TUID[[:space:]].*"
check "inheritable: the seccomp filter is loaded" status_has Seccomp 2
check "inheritable: no_new_privs is set" status_has NoNewPrivs 1
check "inheritable: only NET_ADMIN is permitted" status_has CapPrm $NET_ADMIN
check "inheritable: only NET_ADMIN is effective" status_has CapEff $NET_ADMIN
check "inheritable: it is not passed on" status_has CapInh $NONE

exec_run as_user "$CAPBIN" addr add "$NET.3/24" on "$IF"
expect_exit 1 "plain user: a write fails"
expect_err "^netlink: Operation not permitted$" "plain user: the kernel refuses it"
check "plain user: the address is not set" sh -c "! ip -n $NS -o -4 addr show dev $IF | grep -q ' $NET.3/24 '"
exec_run as_user "$CAPBIN" addr show
expect_exit 0 "plain user: reads still work"
expect_out "$NET.2/24" "plain user: the address is listed"
hold $AS_USER "$CAPBIN" link show
check "plain user: the seccomp filter is loaded" status_has Seccomp 2
check "plain user: no capability is permitted" status_has CapPrm $NONE

exec_run as_user --inh-caps +net_admin "$BIN" addr add "$NET.4/24" on "$IF"
expect_exit 1 "unmarked binary: the inheritable capability alone gives nothing"
summary

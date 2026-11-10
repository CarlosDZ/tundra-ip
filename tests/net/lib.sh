. "$(dirname "$0")/../lib.sh"

NS=tip
IF=tip0
NET=10.77.0
TABLES=$ROOT/build/test/route_tables
WRAP="ip netns exec $NS"

NONE=0000000000000000
NET_ADMIN=0000000000001000

in_ns() {
	ip netns exec "$NS" "$@"
}

has_addr() {
	in_ns ip -o -4 addr show dev "$IF" | grep -q " $1 "
}

has_route() {
	in_ns ip route show table "$2" | grep -q "^$1 "
}

teardown() {
	for pid in $(ip netns pids "$NS" 2>/dev/null); do
		kill "$pid" 2>/dev/null
	done
	ip netns del "$NS" 2>/dev/null
	rm -rf "$WORK" "$TABLES" "$ROOT/build/test/tundra-ip-cap"
}

setup() {
	ip netns del "$NS" 2>/dev/null
	rm -f "$TABLES"
	ip netns add "$NS"
	in_ns ip link set lo up
	in_ns ip link add "$IF" type dummy
}

trap teardown EXIT
trap 'exit 130' INT TERM

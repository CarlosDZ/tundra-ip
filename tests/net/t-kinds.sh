. "$(dirname "$0")/lib.sh"

setup
in_ns ip link add tipv0 type veth peer name tipv1
in_ns ip link add tipt0 type ipip local 10.77.0.2 remote 10.77.0.9
in_ns ip link add docker0 type bridge
in_ns ip link set tipv1 master docker0

has_line() {
	grep -Eq "^[0-9]+ - $1 +[A-Z]+ .*>$2\$" "$OUT"
}

run link show
expect_exit 0 "link show"
check "a physical-like interface has no kind" has_line lo ''
check "a dummy shows its kind" has_line tip0 ' kind dummy'
check "a veth shows its kind" has_line tipv0 ' kind veth'
check "a tunnel shows its kind" has_line tipt0 ' kind ipip'
check "docker0 is a bridge deduced to be Docker's" \
	has_line docker0 ' kind bridge by docker \(deduced\)'
check "a veth on docker0 is deduced to be Docker's" \
	has_line tipv1 ' master docker0 kind veth by docker \(deduced\)'
if grep -Eq '^[0-9]+ - tunl0 ' "$OUT"; then
	check "the fallback tunnel is the kernel's" \
		has_line tunl0 ' kind ipip by kernel \(deduced\)'
fi
run link show --verbose
expect_exit 0 "link show --verbose"
check "the verbose list keeps the kind" has_line docker0 \
	' kind bridge by docker \(deduced\)'
summary

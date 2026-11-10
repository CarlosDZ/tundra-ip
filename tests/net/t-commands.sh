. "$(dirname "$0")/lib.sh"

setup
cat >"$TABLES" <<TABLES
wan = 100

vpn {
    wg = 52
}
TABLES

run link up "$IF"
expect_exit 0 "link up"
check "link up: the interface is up" sh -c "ip -n $NS -o link show $IF | grep -q '[<,]UP[,>]'"
run link set mac 02:11:22:33:44:55 on "$IF"
expect_exit 0 "link set mac"
check "link set mac: applied" sh -c "ip -n $NS -o link show $IF | grep -q 02:11:22:33:44:55"
run link set "$IF" down
expect_exit 0 "link set <interface> down (ip syntax)"
check "link down: the interface is down" sh -c "! ip -n $NS -o link show $IF | grep -q '[<,]UP[,>]'"
run link set dev "$IF" up
expect_exit 0 "link set dev <interface> up (ip syntax)"
run link show --verbose
expect_exit 0 "link show"
expect_out "$IF" "link show: lists the interface"

run addr add "$NET.2/24" on "$IF" metric 50 valid 600 preferred 300
expect_exit 0 "addr add"
check "addr add: applied" has_addr "$NET.2/24"
run addr add "$NET.2/24" on "$IF"
expect_exit 1 "addr add: a duplicate fails"
expect_err "^netlink: File exists$" "addr add: the kernel error is reported"
run addr replace "$NET.2/24" on "$IF" valid 900
expect_exit 0 "addr replace"
run addr add "$NET.3/24" dev "$IF"
expect_exit 0 "addr add (ip syntax)"
run addr show --verbose
expect_exit 0 "addr show"
expect_out "$NET.2/24" "addr show: lists the address"

run route add "$NET.128/25" on "$IF" metric 5
expect_exit 0 "route add: connected"
run route add 10.88.0.0/24 via "$NET.1" on "$IF" table wan src "$NET.2"
expect_exit 0 "route add: named table and source"
check "route add: applied in table 100" has_route 10.88.0.0/24 100
run route add 10.89.0.0/24 via "$NET.1" on "$IF" table vpn.wg
expect_exit 0 "route add: table inside a group"
check "route add: applied in table 52" has_route 10.89.0.0/24 52
run route add 10.90.0.0/24 on "$IF" table vpn
expect_exit 2 "route add: a group is not a table"
run route add default via "$NET.1" on "$IF"
expect_exit 0 "route add default"
run route replace default via "$NET.1" dev "$IF" metric 7
expect_exit 0 "route replace default (ip syntax)"
run route show table wan
expect_exit 0 "route show table <name>"
expect_out "10.88.0.0/24" "route show: lists the route"
run route show table vpn
expect_exit 0 "route show table <group>"
expect_out "10.89.0.0/24" "route show: lists the group's route"
run route show table all --verbose --local
expect_exit 0 "route show table all"
expect_out "wan" "route show: names the table"
run status --verbose --local
expect_exit 0 "status"
expect_out "$IF" "status: lists the interface"

run rule add from "$NET.0/24" table wan priority 500
expect_exit 0 "rule add"
check "rule add: applied" sh -c "ip -n $NS rule show | grep -q '^500:.*from $NET.0/24 lookup 100'"
run rule show
expect_exit 0 "rule show"
expect_out "$NET.0/24" "rule show: lists the rule"
run rule del from "$NET.0/24" table wan priority 500
expect_exit 0 "rule del"
check "rule del: applied" sh -c "! ip -n $NS rule show | grep -q '^500:'"

run route del 10.88.0.0/24 table wan
expect_exit 0 "route del"
check "route del: applied" sh -c "! ip -n $NS route show table 100 | grep -q 10.88.0.0/24"
run route flush on "$IF" table vpn
expect_exit 0 "route flush: a group"
check "route flush: the group is empty" sh -c "! ip -n $NS route show table 52 | grep -q 10.89.0.0/24"
check "route flush: main is untouched" has_route default main
run route flush on "$IF" --all
expect_exit 0 "route flush --all"
check "route flush: no default route left" sh -c "! ip -n $NS route show | grep -q ^default"

run addr del "$NET.3/24" on "$IF"
expect_exit 0 "addr del"
check "addr del: applied" sh -c "! ip -n $NS -o -4 addr show dev $IF | grep -q ' $NET.3/24 '"
run addr flush on "$IF"
expect_exit 0 "addr flush"
check "addr flush: no address left" sh -c "[ -z \"\$(ip -n $NS -o -4 addr show dev $IF)\" ]"
run link down "$IF"
expect_exit 0 "link down"

run link up nosuch0
expect_exit 1 "a missing interface exits with 1"
run addr add "$NET.2" on "$IF"
expect_exit 2 "a missing prefix exits with 2"
run nosuch
expect_exit 2 "an unknown command exits with 2"
run --version
expect_exit 0 "--version exits with 0"
expect_out "^tundra-ip " "--version prints the version"
summary

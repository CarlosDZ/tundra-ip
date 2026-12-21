# tundra-ip

Low-level network configuration tool, developed for Tundra OS, works on any linux — manages links,
addresses, and routes by speaking netlink directly to the kernel.

`tundra-ip` is Tundra's own equivalent of `ip` (iproute2): the tool that
configures and inspects the network at layer 1. It reads and modifies
interfaces, addresses, routing rules, and routing tables.

## Syntax philosophy

`tundra-ip` follows **its own syntax**, which is the canonical way of using
the tool and the one documented here.

Additionally, it understands a subset of common `ip` (iproute2) syntax that
external packages expect. This compatibility layer exists so a symlink
(`ip` -> `tundra-ip`) can satisfy `ip`-dependent software without installing
iproute2 alongside. The `ip`-compatible forms are documented separately in
[Compatibility with ip-dependent packages](#compatibility-with-ip-dependent-packages).

## Requirements

- Linux (uses `NETLINK_ROUTE`).
- Read commands (`show`, `status`) run as a normal user.
- Write commands (`add`, `replace`, `del`, `flush`, `up`, `down`, `set`) require
  `CAP_NET_ADMIN`: root, or the file capability described in
  [Privileges](#privileges).
- Linked against `libseccomp`.

## Privileges

- The package marks the binary with `setcap cap_net_admin+ei`, from the xbps
  `INSTALL` script at the root of this repository (`make install` does not set
  it). The capability is
  inheritable, not permitted: it only becomes active for a caller that already
  carries `CAP_NET_ADMIN` in its inheritable set (the `tundra-networkd` tree).
  Any other user gets a plain binary that can only read.
- Root runs it as before.
- At startup, before reading the command line, it opens its netlink socket,
  drops every capability except `CAP_NET_ADMIN`, sets `no_new_privs` and loads
  a seccomp filter. Any system call outside the filter kills the process.

## Usage

### status

A unified, per-interface view of the network (links + addresses + routes).

```
tundra-ip status [--verbose] [--local]
```

- `--verbose`: show all obtainable information per interface.
- `--local`: include the `local` routing table.

### addr

```
tundra-ip addr show    [--verbose]
tundra-ip addr add     <IP>/<prefix> on <interface> [metric <n>] [valid <s>] [preferred <s>]
tundra-ip addr replace <IP>/<prefix> on <interface> [metric <n>] [valid <s>] [preferred <s>]
tundra-ip addr del     <IP>/<prefix> on <interface>
tundra-ip addr flush   on <interface>
```

### route

```
tundra-ip route show [--verbose] [--local] [table <table>|all]
tundra-ip route add <net>/<prefix> [via <gateway>] on <interface> [metric <n>] [table <table>] [src <ip>]
tundra-ip route add default via <gateway> on <interface> [metric <n>] [table <table>]
tundra-ip route replace <net>/<prefix> [via <gateway>] on <interface> [metric <n>] [table <table>] [src <ip>]
tundra-ip route replace default via <gateway> on <interface> [metric <n>] [table <table>]
tundra-ip route del <net>/<prefix> [on <interface>] [table <table>]
tundra-ip route del default [on <interface>] [table <table>]
tundra-ip route flush on <interface> [table <table>] [--all]
```

- `default` is a destination shorthand for `0.0.0.0/0`.
- `via <gateway>` makes the route go through a gateway; without it, the route
  is directly connected.
- `route flush` clears the `main` table by default; `--all` clears the
  interface's routes in every table.


### rule

```
tundra-ip rule show
tundra-ip rule add from <prefix> table <table> [priority <n>]
tundra-ip rule del from <prefix> table <table> [priority <n>]
```

### link

```
tundra-ip link show [--verbose]
tundra-ip link up      <interface>
tundra-ip link down    <interface>
tundra-ip link set mac <mac> on <interface>
```

`link show` prints one line per interface: index, name, state, MAC
(`MACLESS` without one), link type and flags, then, when they apply:

| Field | Meaning |
|-------|---------|
| `master <interface>` | The bridge or bond it belongs to |
| `kind <kind>` | The kind of a virtual interface (`IFLA_INFO_KIND`): `bridge`, `veth`, `tun`, `wireguard`… A physical one has none |
| `by <creator> (deduced)` | Who created it, deduced from its kind and name: the kernel does not keep it. A `veth` or `tun` on a bridge goes with the bridge |

```
4 - docker0       UP      02:42:ac:11:00:01 ethernet  <BROADCAST, MULTICAST> kind bridge by docker (deduced)
6 - vnet0         UNKNOWN fe:54:00:59:cb:29 ethernet  <BROADCAST, MULTICAST> master virbr0 kind tun by libvirt (deduced)
```

| Creator | Kind and name |
|---------|---------------|
| `docker` | bridge `docker0`, `br-` and 12 hex digits |
| `podman` | bridge `podman<n>`, `cni-podman<n>` |
| `libvirt` | bridge `virbr<n>`; tun `vnet<n>`; tun or dummy `virbr<n>-nic` |
| `lxc`, `lxd`, `incus` | bridge `lxcbr<n>`, `lxdbr<n>`, `incusbr<n>` |
| `waydroid` | bridge `waydroid<n>` |
| `virtualbox`, `vmware` | No kind, `vboxnet<n>`, `vmnet<n>` |
| `tailscale`, `zerotier` | tun `tailscale<n>`, `zt…` |
| `mullvad`, `nordvpn` | wireguard `wg<n>-mullvad`, `nordlynx` |
| `kernel` | The fallback tunnels: `sit0`, `tunl0`, `gre0`, `gretap0`, `erspan0`, `ip6tnl0`, `ip6gre0`, `ip_vti0`, `ip6_vti0` |

## Routing table names

A routing table is referenced by its numeric id, by a reserved name
(`main`, `local`, `default`), or by a name defined in the table map file at
`/etc/tundra/network/route_tables`. In `show`, tables are displayed by name
when they have one, otherwise by number.

The map file assigns names to table ids, optionally grouped:

```
wan = 100
lan = 101

vpn {
    wireguard = 52
    tailscale = 55
}
```

- A loose table is `<name> = <id>`.
- A group is `<name> { ... }` containing tables; a table inside a group is
  referenced as `<group>.<table>` (for example `vpn.tailscale`).
- Names cannot be only digits (a bare number is always an id) and cannot
  collide within the same level.
- Reserved names (`main`/`local`/`default`) and ids cannot be redefined, and
  each id maps to a single name.
- Comments start with `#`.

In `show` and `flush`, `<table>` may be a group name, which expands to all
tables in the group (`route show table vpn` shows every table under `vpn`). In
`add`, `replace`, `del` and `rule`, `<table>` must resolve to a single table (a
group is rejected). Without the map file, only reserved names and numeric ids
are accepted.

## Flags

| Flag        | Meaning                                            |
|-------------|----------------------------------------------------|
| `--verbose` | Show detailed / full information (show and status) |
| `--local`   | Include the `local` routing table (route, status)  |
| `--all`     | Flush routes in all tables (route flush)           |
| `--version` | Print version and exit                             |
| `--help`    | Print usage and exit                               |

Flags may appear in any position on the command line.

## Notes on syntax

- **`on <interface>`** is the canonical preposition for "through this
  interface" (where `ip` uses `dev`).
- **`set mac`** is canonical for changing a MAC address (where `ip` uses
  `set address`).

## Compatibility with ip-dependent packages

> **Status: planned, not yet implemented.**

For software that invokes `ip` directly, `tundra-ip` is intended to accept the
following `ip`-style forms (for use via an `ip` -> `tundra-ip` symlink, not as
the recommended way to use the tool):

```
ip route add default via <gateway> dev <interface>
ip link set <interface> up
ip link set <interface> down
ip link set <interface> address <mac>
```

## Currently unsupported

Planned but not yet implemented:

- IPv6 write operations.
- The `ip`-compatibility layer described above.
- `link add` / `del` (virtual interfaces).
- `link set mtu`.
- `route set-metric`.
- Meta flags like --version and --help

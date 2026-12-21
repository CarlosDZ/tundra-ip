#include "creator.c"
#include "test.h"

#include <string.h>

struct row {
	const char *kind;
	const char *name;
	const char *master_kind;
	const char *master_name;
	const char *creator;
	const char *desc;
};

static const struct row rows[] = {
    {"bridge", "docker0", NULL, NULL, "docker", "docker0 is Docker"},
    {"bridge", "br-3f2a9c1b7d4e", NULL, NULL, "docker",
     "a Docker network bridge is Docker"},
    {"bridge", "br-3f2a9c1b7d4", NULL, NULL, NULL,
     "a bridge with a short id is not Docker"},
    {"bridge", "br-lan", NULL, NULL, NULL, "a named bridge is nobody's"},
    {"veth", "veth1a2b3c4", "bridge", "docker0", "docker",
     "a veth on docker0 is Docker"},
    {"veth", "veth1a2b3c4", NULL, NULL, NULL, "a loose veth is nobody's"},
    {"veth", "vethab", "bridge", "br0", NULL,
     "a veth on a bridge of nobody is nobody's"},
    {"dummy", "tip0", "bridge", "docker0", NULL,
     "only veth and tun follow their bridge"},
    {"bridge", "virbr0", NULL, NULL, "libvirt", "virbr0 is libvirt"},
    {"tun", "virbr0-nic", NULL, NULL, "libvirt", "virbr0-nic is libvirt"},
    {"tun", "vnet12", "bridge", "virbr0", "libvirt", "a guest tap is libvirt"},
    {"bridge", "virbr", NULL, NULL, NULL, "a name needs its digits"},
    {"bridge", "virbr0x", NULL, NULL, NULL, "a name ends where its rule ends"},
    {"tun", "virbr0", NULL, NULL, NULL, "the kind has to match"},
    {"bridge", "lxcbr0", NULL, NULL, "lxc", "lxcbr0 is LXC"},
    {"veth", "vethQ1", "bridge", "lxcbr0", "lxc",
     "a container veth on lxcbr0 is LXC"},
    {"bridge", "incusbr0", NULL, NULL, "incus", "incusbr0 is Incus"},
    {"bridge", "podman0", NULL, NULL, "podman", "podman0 is Podman"},
    {"bridge", "cni-podman1", NULL, NULL, "podman", "cni-podman1 is Podman"},
    {"bridge", "waydroid0", NULL, NULL, "waydroid", "waydroid0 is Waydroid"},
    {NULL, "vboxnet0", NULL, NULL, "virtualbox",
     "a host-only adapter without a kind is VirtualBox"},
    {"dummy", "vboxnet0", NULL, NULL, NULL,
     "a dummy named vboxnet0 is not VirtualBox"},
    {NULL, "vmnet8", NULL, NULL, "vmware", "vmnet8 is VMware"},
    {"tun", "tailscale0", NULL, NULL, "tailscale", "tailscale0 is Tailscale"},
    {"tun", "ztc3q6qjqp", NULL, NULL, "zerotier", "a zt tap is ZeroTier"},
    {"wireguard", "wg0-mullvad", NULL, NULL, "mullvad",
     "wg0-mullvad is Mullvad"},
    {"wireguard", "nordlynx", NULL, NULL, "nordvpn", "nordlynx is NordVPN"},
    {"wireguard", "wg0", NULL, NULL, NULL, "a plain wg0 is nobody's"},
    {"sit", "sit0", NULL, NULL, "kernel", "sit0 is the kernel's"},
    {"ipip", "tunl0", NULL, NULL, "kernel", "tunl0 is the kernel's"},
    {"ipip", "tipt0", NULL, NULL, NULL, "another tunnel is nobody's"},
    {"vti6", "ip6_vti0", NULL, NULL, "kernel", "ip6_vti0 is the kernel's"},
    {NULL, "enp8s0", NULL, NULL, NULL, "a physical interface is nobody's"},
    {"veth", NULL, NULL, NULL, NULL, "no name, no guess"},
};

static int same(const char *a, const char *b) {
	return (!a && !b) || (a && b && strcmp(a, b) == 0);
}

int main(void) {
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		const struct row *r = &rows[i];
		CHECK(same(creator_guess(r->kind, r->name, r->master_kind,
		                         r->master_name),
		           r->creator),
		      r->desc);
	}
	return test_summary();
}

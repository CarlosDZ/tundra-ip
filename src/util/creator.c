#include "creator.h"

#include <string.h>

struct creator_rule {
	const char *kind;
	const char *name;
	const char *creator;
};

static const struct creator_rule creator_rules[] = {
    {"bridge", "docker0", "docker"},
    {"bridge", "br-????????????", "docker"},
    {"bridge", "podman#", "podman"},
    {"bridge", "cni-podman#", "podman"},
    {"bridge", "virbr#", "libvirt"},
    {"tun", "virbr#-nic", "libvirt"},
    {"dummy", "virbr#-nic", "libvirt"},
    {"tun", "vnet#", "libvirt"},
    {"bridge", "lxcbr#", "lxc"},
    {"bridge", "lxdbr#", "lxd"},
    {"bridge", "incusbr#", "incus"},
    {"bridge", "waydroid#", "waydroid"},
    {"", "vboxnet#", "virtualbox"},
    {"", "vmnet#", "vmware"},
    {"tun", "tailscale#", "tailscale"},
    {"tun", "zt*", "zerotier"},
    {"wireguard", "wg#-mullvad", "mullvad"},
    {"wireguard", "nordlynx", "nordvpn"},
    {"sit", "sit0", "kernel"},
    {"ipip", "tunl0", "kernel"},
    {"gre", "gre0", "kernel"},
    {"gretap", "gretap0", "kernel"},
    {"erspan", "erspan0", "kernel"},
    {"ip6tnl", "ip6tnl0", "kernel"},
    {"ip6gre", "ip6gre0", "kernel"},
    {"vti", "ip_vti0", "kernel"},
    {"vti6", "ip6_vti0", "kernel"},
};

static int creator_digit(char c) { return c >= '0' && c <= '9'; }

static int creator_hex(char c) {
	return creator_digit(c) || (c >= 'a' && c <= 'f');
}

static int creator_alnum(char c) {
	return creator_digit(c) || (c >= 'a' && c <= 'z');
}

static int creator_match(const char *pat, const char *s) {
	for (; *pat; pat++) {
		if (*pat == '#' || *pat == '*') {
			int (*in)(char) = *pat == '#' ? creator_digit : creator_alnum;
			if (!in(*s))
				return 0;
			while (in(*s))
				s++;
		} else if (*pat == '?') {
			if (!creator_hex(*s))
				return 0;
			s++;
		} else if (*s++ != *pat) {
			return 0;
		}
	}
	return *s == '\0';
}

static const char *creator_by_rule(const char *kind, const char *name) {
	const char *k = kind ? kind : "";
	for (size_t i = 0; i < sizeof(creator_rules) / sizeof(creator_rules[0]);
	     i++)
		if (strcmp(creator_rules[i].kind, k) == 0 &&
		    creator_match(creator_rules[i].name, name))
			return creator_rules[i].creator;
	return NULL;
}

const char *creator_guess(const char *kind, const char *name,
                          const char *master_kind, const char *master_name) {
	if (!name)
		return NULL;
	const char *c = creator_by_rule(kind, name);
	if (c || !master_name || !kind)
		return c;
	if (strcmp(kind, "veth") != 0 && strcmp(kind, "tun") != 0)
		return NULL;
	return creator_by_rule(master_kind, master_name);
}

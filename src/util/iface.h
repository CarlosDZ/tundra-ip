#ifndef TUNDRA_IFACE_H
#define TUNDRA_IFACE_H

#include <linux/rtnetlink.h>
#include <stddef.h>

struct iface {
	int index;
	char name[16];
	int operstate;
	unsigned short type;
	unsigned char mac[6];
	int has_mac;
	unsigned int flags;
	int mtu;
	char qdisc[16];
	int txqlen;
	int group;
	unsigned char broadcast[6];
	int has_broadcast;
	char kind[16];
};

struct iface_table {
	struct iface *items;
	int count;
	int capacity;
};

void iface_table_init(struct iface_table *t);
int iface_table_add(struct iface_table *t, const struct iface *e);
const char *iface_table_lookup(struct iface_table *t, int index);
const struct iface *iface_table_find(struct iface_table *t, int index);
void iface_link_kind(struct rtattr *linkinfo, char *kind, size_t size);
int iface_table_load(struct iface_table *t);
void iface_table_free(struct iface_table *t);

#endif

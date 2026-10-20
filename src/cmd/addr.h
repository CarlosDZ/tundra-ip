#ifndef TUNDRA_ADDR_H
#define TUNDRA_ADDR_H

struct addr_opts {
	int has_metric;
	unsigned int metric;
	int has_lifetime;
	unsigned int valid;
	unsigned int preferred;
};

int addr_show(int verbose);
int addr_add(const char *ip, int prefixlen, const char *ifname,
             const struct addr_opts *opts);
int addr_replace(const char *ip, int prefixlen, const char *ifname,
                 const struct addr_opts *opts);
int addr_del(const char *ip, int prefixlen, const char *ifname);
int addr_flush(const char *ifname);

#endif

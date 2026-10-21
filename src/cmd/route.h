#ifndef TUNDRA_ROUTE_H
#define TUNDRA_ROUTE_H

struct route_opts {
	int has_metric;
	unsigned int metric;
	int has_table;
	unsigned int table;
	int has_src;
	const char *src;
};

int route_show(int verbose, int local, int mode, const unsigned int *ids,
               int n_ids);
int route_add(const char *dst, int dst_len, const char *gw, const char *ifname,
              int replace, const struct route_opts *opts);
int route_del(const char *dst, int dst_len, const char *ifname,
              const struct route_opts *opts);
int route_flush(const char *ifname, int all, int mode, const unsigned int *ids,
                int n_ids);

#endif

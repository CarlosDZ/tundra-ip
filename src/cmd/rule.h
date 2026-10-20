#ifndef TUNDRA_RULE_H
#define TUNDRA_RULE_H

struct rule_opts {
	int has_priority;
	unsigned int priority;
};

int rule_show(void);
int rule_add(const char *src, int src_len, unsigned int table,
             const struct rule_opts *opts);
int rule_del(const char *src, int src_len, unsigned int table,
             const struct rule_opts *opts);

#endif

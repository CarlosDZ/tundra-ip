#include "rule.h"
#include "exitcodes.h"
#include "netlink.h"
#include "rttables.h"

#include <arpa/inet.h>
#include <linux/fib_rules.h>
#include <linux/rtnetlink.h>
#include <stdio.h>
#include <string.h>

static int rule_modify(int type, int nl_flags, const char *src, int src_len,
                       unsigned int table, const struct rule_opts *opts) {
	struct in_addr srcaddr;
	if (inet_pton(AF_INET, src, &srcaddr) != 1) {
		fprintf(stderr, "invalid address: %s\n", src);
		return ERR_USAGE;
	}

	char buf[256];
	memset(buf, 0, sizeof(buf));

	struct nlmsghdr *nlh = (struct nlmsghdr *)buf;
	nlh->nlmsg_len = NLMSG_LENGTH(sizeof(struct fib_rule_hdr));
	nlh->nlmsg_type = type;
	nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_ACK | nl_flags;

	struct fib_rule_hdr *frh = NLMSG_DATA(nlh);
	frh->family = AF_INET;
	frh->src_len = src_len;
	frh->action = FR_ACT_TO_TBL;

	netlink_add_attr(nlh, sizeof(buf), FRA_SRC, &srcaddr, sizeof(srcaddr));
	netlink_add_attr(nlh, sizeof(buf), FRA_TABLE, &table, sizeof(table));

	if (opts->has_priority)
		netlink_add_attr(nlh, sizeof(buf), FRA_PRIORITY, &opts->priority,
		                 sizeof(opts->priority));

	return netlink_send_change(nlh);
}

int rule_add(const char *src, int src_len, unsigned int table,
             const struct rule_opts *opts) {
	return rule_modify(RTM_NEWRULE, NLM_F_CREATE | NLM_F_EXCL, src, src_len,
	                   table, opts);
}

int rule_del(const char *src, int src_len, unsigned int table,
             const struct rule_opts *opts) {
	return rule_modify(RTM_DELRULE, 0, src, src_len, table, opts);
}

static void print_rule(struct nlmsghdr *nlh, void *ctx) {
	(void)ctx;
	if (nlh->nlmsg_type != RTM_NEWRULE)
		return;

	struct fib_rule_hdr *frh = NLMSG_DATA(nlh);
	if (frh->family != AF_INET)
		return;

	struct rtattr *rta =
	    (struct rtattr *)((char *)frh + NLMSG_ALIGN(sizeof(*frh)));
	int rta_len = nlh->nlmsg_len - NLMSG_LENGTH(sizeof(*frh));

	char src[INET_ADDRSTRLEN] = "all";
	int have_src = 0;
	unsigned int table = frh->table;
	unsigned int priority = 0;

	while (RTA_OK(rta, rta_len)) {
		switch (rta->rta_type) {
		case FRA_SRC:
			inet_ntop(AF_INET, RTA_DATA(rta), src, sizeof(src));
			have_src = 1;
			break;
		case FRA_TABLE:
			table = *(unsigned int *)RTA_DATA(rta);
			break;
		case FRA_PRIORITY:
			priority = *(unsigned int *)RTA_DATA(rta);
			break;
		}
		rta = RTA_NEXT(rta, rta_len);
	}

	printf("%u:\t", priority);

	if (have_src)
		printf("from %s/%d ", src, frh->src_len);
	else
		printf("from all ");

	printf("lookup %s\n", rttables_name(table));
}

int rule_show(void) {
	return netlink_dump(RTM_GETRULE, AF_INET, print_rule, NULL) < 0 ? ERR_FAIL
	                                                                : EXIT_OK;
}

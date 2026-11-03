#include "parser.h"
#include "cmd/commands.h"
#include "exitcodes.h"
#include "help.h"
#include "rttables.h"

#include <errno.h>
#include <linux/rtnetlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int map_exit(int r) {
	if (r == ERR_USAGE)
		return EXIT_USAGE;
	if (r < 0)
		return EXIT_FAIL;
	return EXIT_OK;
}

static int parse_uint(const char *s, unsigned int min, unsigned int max,
                      unsigned int *out) {
	if (s == NULL || *s == '\0')
		return -1;

	errno = 0;
	char *end;
	unsigned long val = strtoul(s, &end, 10);

	if (errno != 0 || *end != '\0')
		return -1;
	if (val < min || val > max)
		return -1;

	*out = (unsigned int)val;
	return 0;
}

static int split_prefix(const char *arg, char *addr_out, size_t size,
                        int *prefix_out) {
	snprintf(addr_out, size, "%s", arg);
	char *slash = strchr(addr_out, '/');
	if (!slash)
		return -1;
	*slash = '\0';

	unsigned int prefix;
	if (parse_uint(slash + 1, 0, 32, &prefix) < 0)
		return -1;
	*prefix_out = (int)prefix;
	return 0;
}

static int parse_table(const char *arg, unsigned int *table_out,
                       int allow_group) {
	int r = rttables_resolve(arg, table_out);
	if (r == 0)
		return 0;
	if (r == RTTABLES_GROUP) {
		if (allow_group)
			return RTTABLES_GROUP;
		fprintf(stderr, "'%s' is a group, expected a table\n", arg);
		return -1;
	}
	fprintf(stderr, "unknown table: %s\n", arg);
	return -1;
}

static void print_version(void) { printf("tundra-ip %s\n", TUNDRA_IP_VERSION); }

static int cmd_link_show(int flags, char **args, int nargs) {
	(void)args;
	(void)nargs;
	return map_exit(link_show(flags & FLAG_VERBOSE));
}

static int cmd_addr_show(int flags, char **args, int nargs) {
	(void)args;
	(void)nargs;
	return map_exit(addr_show(flags & FLAG_VERBOSE));
}

static int cmd_route_show(int flags, char **args, int nargs) {
	int mode = -1;
	unsigned int ids[64];
	int n_ids = 0;

	for (int i = 0; i < nargs; i++) {
		if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			i++;
			if (strcmp(args[i], "all") == 0) {
				mode = -2;
			} else {
				unsigned int t;
				int r = parse_table(args[i], &t, 1);
				if (r == RTTABLES_GROUP) {
					int count;
					if (rttables_resolve_group(args[i], ids, 64, &count) < 0) {
						fprintf(stderr, "unknown table: %s\n", args[i]);
						return EXIT_USAGE;
					}
					mode = 0;
					n_ids = count;
				} else if (r < 0) {
					return EXIT_USAGE;
				} else {
					mode = 0;
					ids[0] = t;
					n_ids = 1;
				}
			}
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return EXIT_USAGE;
		}
	}

	return map_exit(
	    route_show(flags & FLAG_VERBOSE, flags & FLAG_LOCAL, mode, ids, n_ids));
}

static int cmd_status(int flags, char **args, int nargs) {
	(void)args;
	(void)nargs;
	return map_exit(status_show(flags & FLAG_VERBOSE, flags & FLAG_LOCAL));
}

static int parse_addr_args(char **args, int nargs, char *ip_out, size_t ip_size,
                           int *prefix_out, const char **if_out, int allow_opts,
                           struct addr_opts *opts) {
	if (nargs < 3 || strcmp(args[1], "on") != 0)
		return -1;
	if (split_prefix(args[0], ip_out, ip_size, prefix_out) < 0) {
		fprintf(stderr, "missing prefix: %s (expected IP/prefix)\n", args[0]);
		return -2;
	}
	*if_out = args[2];

	opts->has_metric = 0;
	opts->metric = 0;
	opts->has_lifetime = 0;
	opts->valid = 0;
	opts->preferred = 0;

	int have_valid = 0, have_preferred = 0;

	for (int i = 3; i < nargs; i++) {
		if (!allow_opts)
			return -1;

		if (strcmp(args[i], "metric") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts->metric) < 0) {
				fprintf(stderr, "invalid metric: %s\n", args[i]);
				return -2;
			}
			opts->has_metric = 1;
		} else if (strcmp(args[i], "valid") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts->valid) < 0) {
				fprintf(stderr, "invalid valid lifetime: %s\n", args[i]);
				return -2;
			}
			have_valid = 1;
		} else if (strcmp(args[i], "preferred") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts->preferred) < 0) {
				fprintf(stderr, "invalid preferred lifetime: %s\n", args[i]);
				return -2;
			}
			have_preferred = 1;
		} else {
			return -1;
		}
	}

	if (have_preferred && !have_valid) {
		fprintf(stderr, "preferred lifetime requires valid\n");
		return -2;
	}
	if (have_valid) {
		if (!have_preferred)
			opts->preferred = opts->valid;
		if (opts->preferred > opts->valid) {
			fprintf(stderr, "preferred lifetime must be <= valid\n");
			return -2;
		}
		opts->has_lifetime = 1;
	}

	return 0;
}

static int cmd_addr_add(int flags, char **args, int nargs) {
	(void)flags;
	char ip[64];
	int prefix;
	const char *ifname;
	struct addr_opts opts = {0};
	int r = parse_addr_args(args, nargs, ip, sizeof(ip), &prefix, &ifname, 1,
	                        &opts);
	if (r == -1) {
		fprintf(stderr, "usage: tundra-ip addr add <IP>/<prefix> on "
		                "<interface> [metric <n>] [valid <s>] "
		                "[preferred <s>]\n");
		return EXIT_USAGE;
	}
	if (r < 0)
		return EXIT_USAGE;
	return map_exit(addr_add(ip, prefix, ifname, &opts));
}

static int cmd_addr_replace(int flags, char **args, int nargs) {
	(void)flags;
	char ip[64];
	int prefix;
	const char *ifname;
	struct addr_opts opts = {0};
	int r = parse_addr_args(args, nargs, ip, sizeof(ip), &prefix, &ifname, 1,
	                        &opts);
	if (r == -1) {
		fprintf(stderr, "usage: tundra-ip addr replace <IP>/<prefix> on "
		                "<interface> [metric <n>] [valid <s>] "
		                "[preferred <s>]\n");
		return EXIT_USAGE;
	}
	if (r < 0)
		return EXIT_USAGE;
	return map_exit(addr_replace(ip, prefix, ifname, &opts));
}

static int cmd_addr_del(int flags, char **args, int nargs) {
	(void)flags;
	char ip[64];
	int prefix;
	const char *ifname;
	struct addr_opts opts = {0};
	int r = parse_addr_args(args, nargs, ip, sizeof(ip), &prefix, &ifname, 0,
	                        &opts);
	if (r != 0) {
		fprintf(stderr,
		        "usage: tundra-ip addr del <IP>/<prefix> on <interface>\n");
		return EXIT_USAGE;
	}
	return map_exit(addr_del(ip, prefix, ifname));
}

static int cmd_addr_flush(int flags, char **args, int nargs) {
	(void)flags;

	if (nargs != 2 || strcmp(args[0], "on") != 0) {
		fprintf(stderr, "usage: tundra-ip addr flush on <interface>\n");
		return EXIT_USAGE;
	}

	return map_exit(addr_flush(args[1]));
}

static int cmd_link_up(int flags, char **args, int nargs) {
	(void)flags;
	if (nargs != 1) {
		fprintf(stderr, "usage: tundra-ip link up <interface>\n");
		return EXIT_USAGE;
	}
	return map_exit(link_up(args[0]));
}

static int cmd_link_down(int flags, char **args, int nargs) {
	(void)flags;
	if (nargs != 1) {
		fprintf(stderr, "usage: tundra-ip link down <interface>\n");
		return EXIT_USAGE;
	}
	return map_exit(link_down(args[0]));
}

static int cmd_link_set_mac(int flags, char **args, int nargs) {
	(void)flags;

	if (nargs >= 1 && strcmp(args[0], "mac") == 0) {
		if (nargs != 4 || strcmp(args[2], "on") != 0) {
			fprintf(stderr,
			        "usage: tundra-ip link set mac <mac> on <interface>\n");
			return EXIT_USAGE;
		}
		return map_exit(link_set_mac(args[3], args[1]));
	}

	fprintf(stderr, "usage: tundra-ip link set mac <mac> on <interface>\n");
	return EXIT_USAGE;
}

static int parse_route_args(char **args, int nargs, const char **dst_out,
                            char *netbuf, size_t netsize, int *prefix_out,
                            const char **gw_out, const char **if_out,
                            struct route_opts *opts) {
	if (nargs < 1)
		return -1;

	*dst_out = NULL;
	*prefix_out = 0;
	if (strcmp(args[0], "default") != 0) {
		if (split_prefix(args[0], netbuf, netsize, prefix_out) < 0) {
			fprintf(stderr, "missing prefix: %s (expected net/prefix)\n",
			        args[0]);
			return -2;
		}
		*dst_out = netbuf;
	}

	*gw_out = NULL;
	*if_out = NULL;

	for (int i = 1; i < nargs; i++) {
		if (strcmp(args[i], "via") == 0 && i + 1 < nargs) {
			*gw_out = args[++i];
		} else if (strcmp(args[i], "on") == 0 && i + 1 < nargs) {
			*if_out = args[++i];
		} else if (strcmp(args[i], "metric") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts->metric) < 0) {
				fprintf(stderr, "invalid metric: %s\n", args[i]);
				return -2;
			}
			opts->has_metric = 1;
		} else if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			if (parse_table(args[++i], &opts->table, 0) < 0)
				return -2;
			opts->has_table = 1;
		} else if (strcmp(args[i], "src") == 0 && i + 1 < nargs) {
			opts->src = args[++i];
			opts->has_src = 1;
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return -2;
		}
	}

	if (*if_out == NULL) {
		fprintf(stderr, "missing 'on <interface>'\n");
		return -2;
	}
	if (*dst_out == NULL && *gw_out == NULL) {
		fprintf(stderr, "default route requires 'via <gateway>'\n");
		return -2;
	}

	return 0;
}

static int cmd_route_add(int flags, char **args, int nargs) {
	(void)flags;
	const char *dst;
	int prefix;
	char netbuf[64];
	const char *gw;
	const char *ifname;
	struct route_opts opts = {0};

	int r = parse_route_args(args, nargs, &dst, netbuf, sizeof(netbuf), &prefix,
	                         &gw, &ifname, &opts);
	if (r == -1) {
		fprintf(stderr,
		        "usage: tundra-ip route add <net>/<prefix>|default [via <gw>] "
		        "on <interface> [metric <n>] [table <id>] [src <ip>]\n");
		return EXIT_USAGE;
	}
	if (r < 0)
		return EXIT_USAGE;

	return map_exit(route_add(dst, prefix, gw, ifname, 0, &opts));
}

static int cmd_route_replace(int flags, char **args, int nargs) {
	(void)flags;
	const char *dst;
	int prefix;
	char netbuf[64];
	const char *gw;
	const char *ifname;
	struct route_opts opts = {0};

	int r = parse_route_args(args, nargs, &dst, netbuf, sizeof(netbuf), &prefix,
	                         &gw, &ifname, &opts);
	if (r == -1) {
		fprintf(stderr, "usage: tundra-ip route replace <net>/<prefix>|default "
		                "[via <gw>] on <interface> [metric <n>] [table <id>] "
		                "[src <ip>]\n");
		return EXIT_USAGE;
	}
	if (r < 0)
		return EXIT_USAGE;

	return map_exit(route_add(dst, prefix, gw, ifname, 1, &opts));
}

static int cmd_route_del(int flags, char **args, int nargs) {
	(void)flags;

	if (nargs < 1) {
		fprintf(stderr, "usage: tundra-ip route del <net>/<prefix>|default "
		                "[on <interface>] [table <id>]\n");
		return EXIT_USAGE;
	}

	const char *dst = NULL;
	int prefix = 0;
	char netbuf[64];
	if (strcmp(args[0], "default") != 0) {
		if (split_prefix(args[0], netbuf, sizeof(netbuf), &prefix) < 0) {
			fprintf(stderr, "missing prefix: %s (expected net/prefix)\n",
			        args[0]);
			return EXIT_USAGE;
		}
		dst = netbuf;
	}

	const char *ifname = NULL;
	struct route_opts opts = {0};
	for (int i = 1; i < nargs; i++) {
		if (strcmp(args[i], "on") == 0 && i + 1 < nargs) {
			ifname = args[++i];
		} else if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			if (parse_table(args[++i], &opts.table, 0) < 0)
				return EXIT_USAGE;
			opts.has_table = 1;
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return EXIT_USAGE;
		}
	}

	return map_exit(route_del(dst, prefix, ifname, &opts));
}

static int cmd_route_flush(int flags, char **args, int nargs) {
	if (nargs < 2 || strcmp(args[0], "on") != 0) {
		fprintf(stderr, "usage: tundra-ip route flush on <interface> "
		                "[table <id>] [--all]\n");
		return EXIT_USAGE;
	}

	const char *ifname = args[1];
	int mode = -1;
	unsigned int ids[64];
	int n_ids = 0;

	for (int i = 2; i < nargs; i++) {
		if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			i++;
			unsigned int t;
			int r = parse_table(args[i], &t, 1);
			if (r == RTTABLES_GROUP) {
				int count;
				if (rttables_resolve_group(args[i], ids, 64, &count) < 0) {
					fprintf(stderr, "unknown table: %s\n", args[i]);
					return EXIT_USAGE;
				}
				mode = 0;
				n_ids = count;
			} else if (r < 0) {
				return EXIT_USAGE;
			} else {
				mode = 0;
				ids[0] = t;
				n_ids = 1;
			}
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return EXIT_USAGE;
		}
	}

	int all = (flags & FLAG_ALL) ? 1 : 0;
	return map_exit(route_flush(ifname, all, mode, ids, n_ids));
}

static int parse_from(const char *arg, char *ip_out, size_t size,
                      int *prefix_out) {
	const char *slash = strchr(arg, '/');
	if (slash == NULL) {
		snprintf(ip_out, size, "%s", arg);
		*prefix_out = 32;
		return 0;
	}
	return split_prefix(arg, ip_out, size, prefix_out);
}

static int cmd_rule_add(int flags, char **args, int nargs) {
	(void)flags;

	char ip[64];
	int prefix = 0;
	int have_from = 0;
	unsigned int table = 0;
	int have_table = 0;
	struct rule_opts opts = {0};

	for (int i = 0; i < nargs; i++) {
		if (strcmp(args[i], "from") == 0 && i + 1 < nargs) {
			if (parse_from(args[++i], ip, sizeof(ip), &prefix) < 0) {
				fprintf(stderr, "invalid prefix: %s\n", args[i]);
				return EXIT_USAGE;
			}
			have_from = 1;
		} else if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			if (parse_table(args[++i], &table, 0) < 0)
				return EXIT_USAGE;
			have_table = 1;
		} else if (strcmp(args[i], "priority") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts.priority) < 0) {
				fprintf(stderr, "invalid priority: %s\n", args[i]);
				return EXIT_USAGE;
			}
			opts.has_priority = 1;
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return EXIT_USAGE;
		}
	}

	if (!have_from || !have_table) {
		fprintf(stderr, "usage: tundra-ip rule add from <prefix> table <id> "
		                "[priority <n>]\n");
		return EXIT_USAGE;
	}

	return map_exit(rule_add(ip, prefix, table, &opts));
}

static int cmd_rule_del(int flags, char **args, int nargs) {
	(void)flags;

	char ip[64];
	int prefix = 0;
	int have_from = 0;
	unsigned int table = 0;
	int have_table = 0;
	struct rule_opts opts = {0};

	for (int i = 0; i < nargs; i++) {
		if (strcmp(args[i], "from") == 0 && i + 1 < nargs) {
			if (parse_from(args[++i], ip, sizeof(ip), &prefix) < 0) {
				fprintf(stderr, "invalid prefix: %s\n", args[i]);
				return EXIT_USAGE;
			}
			have_from = 1;
		} else if (strcmp(args[i], "table") == 0 && i + 1 < nargs) {
			if (parse_table(args[++i], &table, 0) < 0)
				return EXIT_USAGE;
			have_table = 1;
		} else if (strcmp(args[i], "priority") == 0 && i + 1 < nargs) {
			if (parse_uint(args[++i], 0, 0xFFFFFFFF, &opts.priority) < 0) {
				fprintf(stderr, "invalid priority: %s\n", args[i]);
				return EXIT_USAGE;
			}
			opts.has_priority = 1;
		} else {
			fprintf(stderr, "unexpected argument: %s\n", args[i]);
			return EXIT_USAGE;
		}
	}

	if (!have_from || !have_table) {
		fprintf(stderr, "usage: tundra-ip rule del from <prefix> table <id> "
		                "[priority <n>]\n");
		return EXIT_USAGE;
	}

	return map_exit(rule_del(ip, prefix, table, &opts));
}

static int cmd_rule_show(int flags, char **args, int nargs) {
	(void)flags;
	(void)args;
	(void)nargs;
	return map_exit(rule_show());
}

struct flag_def {
	const char *name;
	int bit;
};

static const struct flag_def known_flags[] = {
    {"--verbose", FLAG_VERBOSE},
    {"--local", FLAG_LOCAL},
    {"--all", FLAG_ALL},
};

struct command {
	const char *obj;
	const char *action;
	int allowed_flags;
	int (*handler)(int flags, char **args, int nargs);
};

static const struct command commands[] = {
    {"link", "show", FLAG_VERBOSE, cmd_link_show},
    {"addr", "show", FLAG_VERBOSE, cmd_addr_show},
    {"route", "show", FLAG_VERBOSE | FLAG_LOCAL, cmd_route_show},
    {"status", "", FLAG_VERBOSE | FLAG_LOCAL, cmd_status},
    {"addr", "add", 0, cmd_addr_add},
    {"addr", "replace", 0, cmd_addr_replace},
    {"addr", "del", 0, cmd_addr_del},
    {"addr", "flush", 0, cmd_addr_flush},
    {"link", "up", 0, cmd_link_up},
    {"link", "down", 0, cmd_link_down},
    {"link", "set", 0, cmd_link_set_mac},
    {"route", "add", 0, cmd_route_add},
    {"route", "replace", 0, cmd_route_replace},
    {"route", "del", 0, cmd_route_del},
    {"route", "flush", FLAG_ALL, cmd_route_flush},
    {"rule", "add", 0, cmd_rule_add},
    {"rule", "del", 0, cmd_rule_del},
    {"rule", "show", 0, cmd_rule_show},
};

static void print_flag_names(int mask) {
	int first = 1;
	for (size_t f = 0; f < sizeof(known_flags) / sizeof(known_flags[0]); f++) {
		if (mask & known_flags[f].bit) {
			fprintf(stderr, "%s%s", first ? "" : ", ", known_flags[f].name);
			first = 0;
		}
	}
}

int parse_and_dispatch(int argc, char *argv[]) {
	int flags = 0;
	char *pos[argc];
	int npos = 0;
	int want_help = 0;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--version") == 0) {
			print_version();
			return 0;
		}
		if (strcmp(argv[i], "--help") == 0)
			want_help = 1;

		if (strncmp(argv[i], "--", 2) == 0) {
			if (strcmp(argv[i], "--help") == 0 ||
			    strcmp(argv[i], "--version") == 0)
				continue;

			int found = 0;
			for (size_t f = 0; f < sizeof(known_flags) / sizeof(known_flags[0]);
			     f++) {
				if (strcmp(argv[i], known_flags[f].name) == 0) {
					flags |= known_flags[f].bit;
					found = 1;
					break;
				}
			}
			if (!found) {
				fprintf(stderr, "unknown option %s. Known options: ", argv[i]);
				print_flag_names(~0);
				fprintf(stderr, "\n");
				return EXIT_USAGE;
			}
		} else if (argv[i][0] == '-' && argv[i][1] != '\0') {
			fprintf(stderr, "unknown option %s. Known options: ", argv[i]);
			print_flag_names(~0);
			fprintf(stderr, "\n");
			return EXIT_USAGE;
		} else {
			pos[npos++] = argv[i];
		}
	}

	if (want_help) {
		help_show(npos >= 1 ? pos[0] : NULL);
		return 0;
	}

	if (npos < 1) {
		fprintf(stderr, "usage: tundra-ip <command> [options]\n");
		return EXIT_USAGE;
	}

	for (size_t c = 0; c < sizeof(commands) / sizeof(commands[0]); c++) {
		int obj_match = strcmp(pos[0], commands[c].obj) == 0;
		int action_match;
		int arg_offset;

		if (commands[c].action[0] == '\0') {
			action_match = 1;
			arg_offset = 1;
		} else {
			action_match =
			    (npos >= 2 && strcmp(pos[1], commands[c].action) == 0);
			arg_offset = 2;
		}

		if (obj_match && action_match) {
			int bad = flags & ~commands[c].allowed_flags;
			if (bad) {
				fprintf(stderr, "invalid option ");
				print_flag_names(bad);
				fprintf(stderr,
				        " for '%s%s%s'. Available options: ", commands[c].obj,
				        commands[c].action[0] ? " " : "", commands[c].action);
				if (commands[c].allowed_flags)
					print_flag_names(commands[c].allowed_flags);
				else
					fprintf(stderr, "none");
				fprintf(stderr, "\n");
				return EXIT_USAGE;
			}
			char **cmd_args = pos + arg_offset;
			int cmd_nargs = npos - arg_offset;
			return commands[c].handler(flags, cmd_args, cmd_nargs);
		}
	}

	if (npos >= 2)
		fprintf(stderr, "unknown command: %s %s\n", pos[0], pos[1]);
	else
		fprintf(stderr, "unknown command: %s\n", pos[0]);
	return EXIT_USAGE;
}

#include "rttables.h"

#include <ctype.h>
#include <linux/rtnetlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef RTTABLES_PATH
#define RTTABLES_PATH "/etc/tundra/network/route_tables"
#endif

struct rt_table {
	char name[32];
	unsigned int id;
	int group;
};

struct rt_group {
	char name[32];
};

static struct rt_table *tables;
static int n_tables;
static struct rt_group *groups;
static int n_groups;
static int loaded;
static char *raw;
static size_t raw_len;

static int find_group(const char *name) {
	for (int i = 0; i < n_groups; i++)
		if (strcmp(groups[i].name, name) == 0)
			return i;
	return -1;
}

static int name_in_level(const char *name, int group) {
	for (int i = 0; i < n_tables; i++)
		if (tables[i].group == group && strcmp(tables[i].name, name) == 0)
			return 1;
	if (group == -1)
		for (int i = 0; i < n_groups; i++)
			if (strcmp(groups[i].name, name) == 0)
				return 1;
	return 0;
}

static int id_exists(unsigned int id) {
	for (int i = 0; i < n_tables; i++)
		if (tables[i].id == id)
			return 1;
	return 0;
}

static int name_is_valid(const char *name) {
	if (name[0] == '\0')
		return 0;
	int all_digits = 1;
	for (const char *p = name; *p; p++) {
		if (strchr(" \t\n{}=#.", *p) != NULL)
			return 0;
		if (!isdigit((unsigned char)*p))
			all_digits = 0;
	}
	return !all_digits;
}

static int is_reserved(const char *name) {
	return strcmp(name, "main") == 0 || strcmp(name, "local") == 0 ||
	       strcmp(name, "default") == 0;
}

void rttables_preload(void) {
	FILE *f = fopen(RTTABLES_PATH, "r");
	if (f == NULL)
		return;

	size_t cap = 0;
	for (;;) {
		if (raw_len == cap) {
			cap = cap ? cap * 2 : 4096;
			char *tmp = realloc(raw, cap);
			if (tmp == NULL)
				break;
			raw = tmp;
		}
		size_t n = fread(raw + raw_len, 1, cap - raw_len, f);
		if (n == 0)
			break;
		raw_len += n;
	}

	fclose(f);
}

static void rttables_load(void) {
	loaded = 1;

	if (raw_len == 0)
		return;
	FILE *f = fmemopen(raw, raw_len, "r");
	if (f == NULL)
		return;

	char line[256];
	int cur_group = -1;
	int lineno = 0;

	while (fgets(line, sizeof(line), f)) {
		lineno++;

		char *s = line;
		while (isspace((unsigned char)*s))
			s++;
		char *hash = strchr(s, '#');
		if (hash)
			*hash = '\0';
		char *end = s + strlen(s);
		while (end > s && isspace((unsigned char)end[-1]))
			*--end = '\0';
		if (*s == '\0')
			continue;

		if (strcmp(s, "}") == 0) {
			if (cur_group == -1) {
				fprintf(stderr, "%s:%d: unexpected '}'\n", RTTABLES_PATH,
				        lineno);
				continue;
			}
			cur_group = -1;
			continue;
		}

		char *brace = strchr(s, '{');
		if (brace) {
			*brace = '\0';
			char *gend = brace;
			while (gend > s && isspace((unsigned char)gend[-1]))
				*--gend = '\0';

			if (cur_group != -1) {
				fprintf(stderr, "%s:%d: nested groups not supported\n",
				        RTTABLES_PATH, lineno);
				continue;
			}
			if (!name_is_valid(s) || is_reserved(s) || name_in_level(s, -1)) {
				fprintf(stderr, "%s:%d: invalid or duplicate name: %s\n",
				        RTTABLES_PATH, lineno, s);
				continue;
			}
			groups = realloc(groups, (n_groups + 1) * sizeof(*groups));
			snprintf(groups[n_groups].name, sizeof(groups[0].name), "%s", s);
			cur_group = n_groups;
			n_groups++;
			continue;
		}

		char *eq = strchr(s, '=');
		if (eq) {
			*eq = '\0';
			char *nend = eq;
			while (nend > s && isspace((unsigned char)nend[-1]))
				*--nend = '\0';
			char *val = eq + 1;
			while (isspace((unsigned char)*val))
				val++;

			char *endp;
			unsigned long id = strtoul(val, &endp, 10);
			if (*val == '\0' || *endp != '\0') {
				fprintf(stderr, "%s:%d: invalid id: %s\n", RTTABLES_PATH,
				        lineno, val);
				continue;
			}
			if (!name_is_valid(s) || is_reserved(s) ||
			    name_in_level(s, cur_group)) {
				fprintf(stderr, "%s:%d: invalid or duplicate name: %s\n",
				        RTTABLES_PATH, lineno, s);
				continue;
			}
			if (id_exists((unsigned int)id)) {
				fprintf(stderr, "%s:%d: duplicate id: %lu\n", RTTABLES_PATH,
				        lineno, id);
				continue;
			}
			tables = realloc(tables, (n_tables + 1) * sizeof(*tables));
			snprintf(tables[n_tables].name, sizeof(tables[0].name), "%s", s);
			tables[n_tables].id = (unsigned int)id;
			tables[n_tables].group = cur_group;
			n_tables++;
			continue;
		}

		fprintf(stderr, "%s:%d: malformed line: %s\n", RTTABLES_PATH, lineno,
		        s);
	}

	fclose(f);
}

static unsigned int reserved_id(const char *name) {
	if (strcmp(name, "main") == 0)
		return RT_TABLE_MAIN;
	if (strcmp(name, "local") == 0)
		return RT_TABLE_LOCAL;
	if (strcmp(name, "default") == 0)
		return RT_TABLE_DEFAULT;
	return 0;
}

int rttables_resolve(const char *name, unsigned int *id_out) {
	if (!loaded)
		rttables_load();

	int all_digits = 1;
	for (const char *p = name; *p; p++)
		if (!isdigit((unsigned char)*p)) {
			all_digits = 0;
			break;
		}
	if (name[0] != '\0' && all_digits) {
		*id_out = (unsigned int)strtoul(name, NULL, 10);
		return 0;
	}

	if (is_reserved(name)) {
		*id_out = reserved_id(name);
		return 0;
	}

	const char *dot = strchr(name, '.');
	if (dot) {
		char gname[32];
		size_t glen = (size_t)(dot - name);
		if (glen >= sizeof(gname))
			return -1;
		memcpy(gname, name, glen);
		gname[glen] = '\0';
		const char *tname = dot + 1;

		int g = find_group(gname);
		if (g == -1)
			return -1;
		for (int i = 0; i < n_tables; i++)
			if (tables[i].group == g && strcmp(tables[i].name, tname) == 0) {
				*id_out = tables[i].id;
				return 0;
			}
		return -1;
	}

	for (int i = 0; i < n_tables; i++)
		if (tables[i].group == -1 && strcmp(tables[i].name, name) == 0) {
			*id_out = tables[i].id;
			return 0;
		}

	if (find_group(name) != -1)
		return RTTABLES_GROUP;

	return -1;
}

const char *rttables_name(unsigned int id) {
	if (!loaded)
		rttables_load();

	if (id == RT_TABLE_MAIN)
		return "main";
	if (id == RT_TABLE_LOCAL)
		return "local";
	if (id == RT_TABLE_DEFAULT)
		return "default";

	for (int i = 0; i < n_tables; i++)
		if (tables[i].id == id) {
			static char buf[72];
			if (tables[i].group == -1)
				snprintf(buf, sizeof(buf), "%s", tables[i].name);
			else
				snprintf(buf, sizeof(buf), "%s.%s",
				         groups[tables[i].group].name, tables[i].name);
			return buf;
		}

	static char num[16];
	snprintf(num, sizeof(num), "%u", id);
	return num;
}

int rttables_resolve_group(const char *name, unsigned int *ids_out, int max,
                           int *count_out) {
	if (!loaded)
		rttables_load();

	int g = find_group(name);
	if (g == -1)
		return -1;

	int n = 0;
	for (int i = 0; i < n_tables; i++)
		if (tables[i].group == g && n < max)
			ids_out[n++] = tables[i].id;

	*count_out = n;
	return 0;
}

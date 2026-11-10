#ifndef TUNDRA_RTTABLES_H
#define TUNDRA_RTTABLES_H

#define RTTABLES_GROUP -2

void rttables_preload(void);
int rttables_resolve(const char *name, unsigned int *id_out);
const char *rttables_name(unsigned int id);
int rttables_resolve_group(const char *name, unsigned int *ids_out, int max,
                           int *count_out);

#endif

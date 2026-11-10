#ifndef TUNDRA_SANDBOX_H
#define TUNDRA_SANDBOX_H

#include <linux/capability.h>

void sandbox_caps_keep(struct __user_cap_data_struct data[2]);
int sandbox_enter(int nl_fd);

#endif

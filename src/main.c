#include "color.h"
#include "compat.h"
#include "exitcodes.h"
#include "netlink.h"
#include "parser.h"
#include "rttables.h"
#include "sandbox.h"

#include <stdio.h>

int main(int argc, char *argv[]) {
	color_init();
	rttables_preload();

	if (sandbox_enter(netlink_init()) < 0)
		return EXIT_FAIL;

	char *targv[64];
	int targc = compat_translate(argc, argv, targv, 64);
	if (targc < 0) {
		fprintf(stderr, "too many arguments\n");
		return EXIT_USAGE;
	}

	return parse_and_dispatch(targc, targv);
}

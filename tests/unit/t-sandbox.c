#include "sandbox.c"
#include "test.h"

#define NET_ADMIN (1u << CAP_NET_ADMIN)

static struct __user_cap_data_struct data[2];

static void fill(__u32 permitted_lo) {
	data[0].effective = permitted_lo;
	data[0].permitted = permitted_lo;
	data[0].inheritable = 0xffffffff;
	data[1].effective = 0x1ff;
	data[1].permitted = 0x1ff;
	data[1].inheritable = 0x1ff;
}

static int high_word_empty(void) {
	return data[1].effective == 0 && data[1].permitted == 0 &&
	       data[1].inheritable == 0;
}

int main(void) {
	fill(0xffffffff);
	sandbox_caps_keep(data);
	CHECK(data[0].permitted == NET_ADMIN, "root keeps only NET_ADMIN");
	CHECK(data[0].effective == NET_ADMIN, "NET_ADMIN stays effective");
	CHECK(data[0].inheritable == 0, "nothing stays inheritable");
	CHECK(high_word_empty(), "capabilities above 31 are dropped");

	fill(NET_ADMIN);
	sandbox_caps_keep(data);
	CHECK(data[0].permitted == NET_ADMIN && data[0].effective == NET_ADMIN,
	      "a caller with just NET_ADMIN keeps it");

	fill(~NET_ADMIN);
	sandbox_caps_keep(data);
	CHECK(data[0].permitted == 0 && data[0].effective == 0,
	      "NET_ADMIN is not gained when it was not permitted");

	fill(0);
	sandbox_caps_keep(data);
	CHECK(data[0].permitted == 0 && data[0].effective == 0 &&
	          data[0].inheritable == 0 && high_word_empty(),
	      "a caller without capabilities ends with none");
	return test_summary();
}

CC = gcc
VERSION = $(shell grep '^version=' metapkg | cut -d= -f2)

TUNDRA_STD = -std=c11
TUNDRA_DEFS = -D_GNU_SOURCE -DTUNDRA_IP_VERSION=\"$(VERSION)\"
TUNDRA_INC = -Isrc -Isrc/net -Isrc/util -Isrc/cmd
TUNDRA_LIBS = -lseccomp

CFLAGS ?= -Wall -Wextra -O2

TARGET = tundra-ip

SRCS = $(wildcard src/*.c src/net/*.c src/util/*.c src/cmd/*.c)
OBJS = $(SRCS:.c=.o)
DEPS = $(OBJS:.o=.d)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $(TARGET) $(OBJS) $(TUNDRA_LIBS)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TUNDRA_STD) $(TUNDRA_INC) $(TUNDRA_DEFS) \
		-MMD -MP -c $< -o $@

$(OBJS): Makefile metapkg

-include $(DEPS)

clean:
	rm -f $(TARGET) $(OBJS) $(DEPS)
	rm -rf $(BUILD)

BUILD = build
TEST_BUILD = $(BUILD)/test
TEST_BIN = $(TEST_BUILD)/tundra-ip
TEST_DEFS = -D_GNU_SOURCE -DTUNDRA_IP_VERSION=\"$(VERSION)-test\" \
            -DRTTABLES_PATH=\"$(CURDIR)/$(TEST_BUILD)/route_tables\"

$(TEST_BIN): FORCE
	@mkdir -p $(dir $@)
	$(CC) $(TUNDRA_STD) $(CFLAGS) $(TUNDRA_INC) $(TEST_DEFS) -o $@ $(SRCS) \
		$(TUNDRA_LIBS)

HDRS = $(wildcard src/*.h src/net/*.h src/util/*.h src/cmd/*.h)
UNIT_FLAGS = -g -fsanitize=address,undefined -fno-sanitize-recover=undefined \
             -fno-omit-frame-pointer
UNIT_TESTS = $(patsubst tests/unit/%.c,$(TEST_BUILD)/unit/%,$(wildcard tests/unit/*.c))

$(TEST_BUILD)/unit/%: tests/unit/%.c tests/unit/test.h $(SRCS) $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(TUNDRA_STD) $(CFLAGS) $(UNIT_FLAGS) $(TUNDRA_INC) -Itests/unit \
		-D_GNU_SOURCE -o $@ $< $(TUNDRA_LIBS)

check-unit: $(UNIT_TESTS) $(TEST_BIN)
	@rc=0; for t in $(UNIT_TESTS); do echo "# $$t"; $$t || rc=1; done; \
		echo "# tests/user/t-filter.sh"; sh tests/user/t-filter.sh || rc=1; \
		exit $$rc

check: check-unit
	@sh tests/net/run.sh

FORCE:

PREFIX ?= /usr
DESTDIR ?=

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)
	install -Dm644 LICENSE $(DESTDIR)$(PREFIX)/share/licenses/$(TARGET)/LICENSE
	install -Dm644 etc/route_tables $(DESTDIR)/etc/tundra/network/route_tables

install-ip: install
	ln -sf $(TARGET) $(DESTDIR)$(PREFIX)/bin/ip

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)
	rm -f $(DESTDIR)$(PREFIX)/bin/ip
	rm -rf $(DESTDIR)$(PREFIX)/share/licenses/$(TARGET)

.PHONY: install install-ip uninstall clean check check-unit FORCE

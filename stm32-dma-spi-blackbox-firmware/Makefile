CC      ?= gcc
SRC_DIR ?= ..
BUILD   := build

# Driver files that must not be built on the host
EXCLUDE := main.c syscalls.c sysmem.c system_stm32f4xx.c startup%.c

DRV_SRCS := $(filter-out $(addprefix $(SRC_DIR)/,$(EXCLUDE)),$(wildcard $(SRC_DIR)/*.c))
TESTS    := $(basename $(wildcard test_*.c))

CFLAGS := -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter \
          -Wno-pointer-to-int-cast -g -MMD -MP -I fake -I $(SRC_DIR)

flags_O0  := -O0
flags_O2  := -O2
flags_san := -O1 -fno-omit-frame-pointer -fsanitize=address,undefined
flags_cov := -O0 --coverage

.PHONY: all test san cov clean
all: test
test: test-O0 test-O2
san:  test-san
cov:  test-cov
	gcov -b -o $(BUILD)/cov/drv $(DRV_SRCS)

# One set of rules per variant: build/<variant>/{drv,tst,bin}
define VARIANT
DRV_OBJS_$(1) := $(patsubst $(SRC_DIR)/%.c,$(BUILD)/$(1)/drv/%.o,$(DRV_SRCS))

$(BUILD)/$(1)/drv/%.o: $(SRC_DIR)/%.c
	@mkdir -p $$(@D)
	$(CC) $(CFLAGS) $(flags_$(1)) -c $$< -o $$@

$(BUILD)/$(1)/tst/%.o: %.c
	@mkdir -p $$(@D)
	$(CC) $(CFLAGS) $(flags_$(1)) -c $$< -o $$@

$(BUILD)/$(1)/libdrv.a: $$(DRV_OBJS_$(1))
	$(AR) rcs $$@ $$^

$(BUILD)/$(1)/bin/%: $(BUILD)/$(1)/tst/%.o $(BUILD)/$(1)/libdrv.a
	@mkdir -p $$(@D)
	$(CC) $(flags_$(1)) $$^ -o $$@

test-$(1): $(addprefix $(BUILD)/$(1)/bin/,$(TESTS))
	@for t in $$^; do echo "== $$$$t"; ./$$$$t || exit 1; done
endef

$(foreach v,O0 O2 san cov,$(eval $(call VARIANT,$(v))))

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

clean:
	rm -rf $(BUILD) *.gcov
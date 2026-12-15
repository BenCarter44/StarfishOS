CC = gcc-15
AR ?= ar
ARFLAGS := rcs
CFLAGS ?= -std=c23 -Wall -Wextra -O0 -g3
CPPFLAGS += -Ibacking/include -Icore/include -Ifront/include -Ihelpers/include
LDFLAGS ?=
LDLIBS ?=

BUILD_DIRS := backing/build core/build front/build helpers/build

BACKING_SRCS := $(shell find backing -type f -name '*.c' -not -path 'backing/build/*')
CORE_SRCS := $(filter-out core/src/boot.c,$(shell find core -type f -name '*.c' -not -path 'core/build/*'))
FRONT_SRCS := $(shell find front -type f -name '*.c' -not -path 'front/build/*')
HELPER_SRCS := $(shell find helpers -type f -name '*.c' -not -path 'helpers/build/*')

BACKING_OBJS := $(patsubst backing/%.c,backing/build/%.o,$(BACKING_SRCS))
CORE_OBJS := $(patsubst core/%.c,core/build/%.o,$(CORE_SRCS))
FRONT_OBJS := $(patsubst front/%.c,front/build/%.o,$(FRONT_SRCS))
HELPER_OBJS := $(patsubst helpers/%.c,helpers/build/%.o,$(HELPER_SRCS))
BOOT_OBJ := core/build/boot.o
BACKING_LIB := backing/build/libbacking.a
FRONT_LIB := front/build/libfront.a
HELPER_LIB := helpers/build/libhelpers.a
DEPFILES := $(BACKING_OBJS:.o=.d) $(CORE_OBJS:.o=.d) \
	$(FRONT_OBJS:.o=.d) $(HELPER_OBJS:.o=.d) $(BOOT_OBJ:.o=.d)

.PHONY: all clean

all: starfishOS

starfishOS: $(CORE_OBJS) $(BOOT_OBJ) $(FRONT_LIB) $(BACKING_LIB) $(HELPER_LIB)
	$(CC) $(LDFLAGS) -o $@ $(CORE_OBJS) $(BOOT_OBJ) \
		$(FRONT_LIB) $(BACKING_LIB) $(HELPER_LIB) $(LDLIBS)

$(BUILD_DIRS):
	mkdir -p $@

backing/build/%.o: backing/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

backing/build/linux/%.o: CPPFLAGS += -Ibacking/linux/include

$(BACKING_LIB): $(BACKING_OBJS) | backing/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

core/build/boot.o: core/src/boot.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

core/build/%.o: core/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

front/build/%.o: front/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(FRONT_LIB): $(FRONT_OBJS) | front/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

helpers/build/%.o: helpers/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(HELPER_LIB): $(HELPER_OBJS) | helpers/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

clean:
	rm -rf $(BUILD_DIRS) starfishOS

-include $(DEPFILES)

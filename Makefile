CC = gcc-15
AR ?= ar
ARFLAGS := rcs
CFLAGS ?= -std=c23 -Wall -Wextra -O0 -g3
FREESTANDING_CFLAGS := $(CFLAGS) -ffreestanding -fno-builtin
CPPFLAGS += -Iincludes
LDFLAGS ?=
LDLIBS ?=

BUILD_DIRS := backend/build core/build frontend/build helpers/build usermode/build

BACKEND_SRCS := $(shell find backend -type f -name '*.c' -not -path 'backend/build/*')
BACKEND_ASM_SRCS := $(shell find backend -type f -name '*.S' -not -path 'backend/build/*')
CORE_SRCS := $(filter-out core/start.c,$(shell find core -type f -name '*.c' -not -path 'core/build/*'))
FRONTEND_SRCS := $(shell find frontend -type f -name '*.c' -not -path 'frontend/build/*')
HELPER_SRCS := $(shell find helpers -type f -name '*.c' -not -path 'helpers/build/*')
USERMODE_SRCS := $(shell find usermode -type f -name '*.c' -not -path 'usermode/build/*')
BACKEND_CFLAGS = $(FREESTANDING_CFLAGS)

BACKEND_OBJS := $(patsubst backend/%.c,backend/build/%.o,$(BACKEND_SRCS)) \
	$(patsubst backend/%.S,backend/build/%.o,$(BACKEND_ASM_SRCS))
CORE_OBJS := $(patsubst core/%.c,core/build/%.o,$(CORE_SRCS))
FRONTEND_OBJS := $(patsubst frontend/%.c,frontend/build/%.o,$(FRONTEND_SRCS))
HELPER_OBJS := $(patsubst helpers/%.c,helpers/build/%.o,$(HELPER_SRCS))
USERMODE_OBJS := $(patsubst usermode/%.c,usermode/build/%.o,$(USERMODE_SRCS))
START_OBJ := core/build/start.o
BACKEND_LIB := backend/build/libbackend.a
FRONTEND_LIB := frontend/build/libfrontend.a
HELPER_LIB := helpers/build/libhelpers.a
USERMODE_LIB := usermode/build/libusermode.a
DEPFILES := $(BACKEND_OBJS:.o=.d) $(CORE_OBJS:.o=.d) \
	$(FRONTEND_OBJS:.o=.d) $(HELPER_OBJS:.o=.d) \
	$(USERMODE_OBJS:.o=.d) $(START_OBJ:.o=.d)

.PHONY: all clean

all: starfishOS

starfishOS: $(CORE_OBJS) $(START_OBJ) $(USERMODE_LIB) $(FRONTEND_LIB) $(BACKEND_LIB) $(HELPER_LIB)
	$(CC) $(LDFLAGS) -o $@ $(CORE_OBJS) $(START_OBJ) \
		$(USERMODE_LIB) $(FRONTEND_LIB) \
		-Wl,--start-group $(BACKEND_LIB) $(HELPER_LIB) -Wl,--end-group $(LDLIBS)

$(BUILD_DIRS):
	mkdir -p $@

backend/build/%.o: backend/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(BACKEND_CFLAGS) -MMD -MP -c $< -o $@

backend/build/%.o: backend/%.S | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -g3 -MMD -MP -c $< -o $@

backend/build/linux/%.o: BACKEND_CFLAGS = $(CFLAGS)
backend/build/linux/%.o: CPPFLAGS += -Ibackend/linux/include -D_POSIX_C_SOURCE=200809L

$(BACKEND_LIB): $(BACKEND_OBJS) | backend/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

core/build/start.o: core/start.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(FREESTANDING_CFLAGS) -MMD -MP -c $< -o $@

core/build/%.o: core/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(FREESTANDING_CFLAGS) -MMD -MP -c $< -o $@

frontend/build/%.o: frontend/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(FREESTANDING_CFLAGS) -MMD -MP -c $< -o $@

$(FRONTEND_LIB): $(FRONTEND_OBJS) | frontend/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

helpers/build/%.o: helpers/%.c | $(BUILD_DIRS)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(FREESTANDING_CFLAGS) -MMD -MP -c $< -o $@

$(HELPER_LIB): $(HELPER_OBJS) | helpers/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

usermode/build/%.o: usermode/%.c | usermode/build
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -Iusermode/include $(FREESTANDING_CFLAGS) -MMD -MP -c $< -o $@

$(USERMODE_LIB): $(USERMODE_OBJS) | usermode/build
	rm -f $@
	$(AR) $(ARFLAGS) $@ $^

clean:
	rm -rf $(BUILD_DIRS) starfishOS

-include $(DEPFILES)

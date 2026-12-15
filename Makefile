CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wpedantic -Wconversion -Wshadow -g -O1
SANITIZE ?= -fsanitize=address,undefined
BUILD_DIR := test_build

CORE_SRCS := \
	components/ev2g_core/src/ev2g_battery.c \
	components/ev2g_core/src/ev2g_events.c \
	components/ev2g_core/src/ev2g_telemetry.c \
	components/ev2g_core/src/ev2g_transport.c \
	components/ev2g_core/src/ev2g_relays.c \
	components/ev2g_protocol/src/ev2g_protocol.c \
	components/ev2g_protocol/src/ev2g_http.c \
	lib/ev2g_rt/src/ev2g_rt_queue.c \
	lib/ev2g_rt/src/ev2g_rt_snapshot.c \
	lib/ev2g_rt/src/ev2g_rt_actor.c

TEST_SRCS := \
	test/fake_hal.c \
	test/fake_rt_os.c \
	test/test_ev2g.c

SIM_SRCS := \
	test/fake_hal.c \
	sim/ev2g_sim.c

INCLUDES := -Icomponents/ev2g_core/include -Icomponents/ev2g_protocol/include -Ilib/ev2g_rt/include -Itest

.PHONY: test-host sim clean lint

test-host:
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(SANITIZE) $(INCLUDES) $(CORE_SRCS) $(TEST_SRCS) -o $(BUILD_DIR)/test_ev2g
	./$(BUILD_DIR)/test_ev2g

sim:
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(CORE_SRCS) $(SIM_SRCS) -o $(BUILD_DIR)/ev2g_sim
	./$(BUILD_DIR)/ev2g_sim

lint:
	@bash .claude/hooks/anti-slop.sh --all

clean:
	@rm -rf $(BUILD_DIR)

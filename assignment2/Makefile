# $@: target
# $^: all prerequisites
# $<: first prerequisite

# ===============================
#  Compiler and Flags
# ===============================
CC = gcc
CFLAGS = -O3 -Wall -Wextra -Werror -std=c99
LDFLAGS = -L$(LIB)
DEPFLAGS = -MMD -MP
LDLIBS = -lpthread
SERVER_LDLIBS = -lmc_server
CLIENT_LDLIBS = -lmc_client

# ===============================
#  Directories
# ===============================
SRC = src
SRC_LIB = $(SRC)/lib
INCLUDE = include
INTERNAL = $(SRC_LIB)/internal
BUILD = build
LIB = lib
BIN = bin

# ===============================
#  Targets and Files
# ===============================
SERVER_OBJS = $(BUILD)/mc_server.o $(BUILD)/mc_server_dispatch.o $(BUILD)/mc_server_util.o
CLIENT_OBJS = $(BUILD)/mc_client.o $(BUILD)/mc_client_dispatch.o $(BUILD)/mc_client_cmds.o
SERVER_LIB = $(LIB)/libmc_server.a
CLIENT_LIB = $(LIB)/libmc_client.a
SERVER_MAIN = $(BUILD)/server.o
CLIENT_MAIN = $(BUILD)/client.o
SERVER_BIN = $(BIN)/server
CLIENT_BIN = $(BIN)/client
TARGETS = $(SERVER_BIN) $(CLIENT_BIN)

.PHONY: all clean rebuild

all: $(TARGETS)

rebuild: clean all

# ===============================
#  Executables
# ===============================
$(SERVER_BIN): $(SERVER_MAIN) $(SERVER_LIB)
	@mkdir -p $(BIN)
	$(CC) -o $@ $< $(LDFLAGS) $(LDLIBS) $(SERVER_LDLIBS)

$(CLIENT_BIN): $(CLIENT_MAIN) $(CLIENT_LIB)
	@mkdir -p $(BIN)
	$(CC) -o $@ $< $(LDFLAGS) $(LDLIBS) $(CLIENT_LDLIBS)
# ===============================
#  Libraries
# ===============================
$(SERVER_LIB): $(SERVER_OBJS)
	@mkdir -p $(LIB)
	ar rcs $@ $^

$(CLIENT_LIB): $(CLIENT_OBJS)
	@mkdir -p $(LIB)
	ar rcs $@ $^

# ===============================
#  Object compilation
# ===============================
$(BUILD)/%.o: $(SRC_LIB)/%.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEPFLAGS) -I$(INCLUDE) -I$(INTERNAL) -c $< -o $@

$(BUILD)/%.o: $(SRC)/%.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(DEPFLAGS) -I$(INCLUDE) -c $< -o $@
# ===============================
#  Clean up
# ===============================
clean:
	rm -rf $(BUILD) $(LIB) $(BIN)

-include $(BUILD)/*.d
# Compiler and Flags
CC = gcc
CFLAGS = -Wall -IInc -pthread
LDFLAGS = -pthread -lrt

# Executable names
TARGETS = central_ecu bms_node mcu_node

all: $(TARGETS)

# Compile Central ECU (Parent Process)
central_ecu: Src/central_ecu.c Src/logger.c
	@echo "Compiling Central ECU (Parent Process)..."
	$(CC) $(CFLAGS) Src/central_ecu.c Src/logger.c -o central_ecu $(LDFLAGS)

# Compile BMS Node (Child Process 1)
bms_node: Src/bms_node.c Src/logger.c
	@echo "Compiling BMS Node (Child Process)..."
	$(CC) $(CFLAGS) Src/bms_node.c Src/logger.c -o bms_node $(LDFLAGS)

# Compile MCU Node (Child Process 2)
mcu_node: Src/mcu_node.c Src/logger.c
	@echo "Compiling MCU Node (Child Process)..."
	$(CC) $(CFLAGS) Src/mcu_node.c Src/logger.c -o mcu_node $(LDFLAGS)

# Run the simulation (compiles everything first, then runs the parent)
run: all
	@echo "Starting EV ECU Simulation..."
	./central_ecu

# Clean build artifacts and IPC remnants
clean:
	@echo "Cleaning up project..."
	rm -f $(TARGETS) logging/Error.log
	rm -f /dev/mqueue/bms_queue /dev/mqueue/mcu_queue
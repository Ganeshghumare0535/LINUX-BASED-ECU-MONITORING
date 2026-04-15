
LINUX BASED ECU MONITORING

A C-based Linux simulation of an Electric Vehicle (EV) ECU that monitors subsystem data, detects faults, and performs safe shutdown.


What it does

* Simulates a Central ECU managing multiple vehicle  subsystems
* Reads telemetry data from battery and motor datasets
* Runs each subsystem as a separate process
* Detects abnormal conditions (low battery, high RPM, etc.)
* Sends fault alerts to the ECU using IPC
* Logs errors safely using synchronization
* Gracefully shuts down the system on critical faults


Features

* Multi-process system using `fork()`
* IPC using "pipes" and "POSIX message queues"
* Multithreading with `pthreads`
* Synchronization using "POSIX semaphores"
* Signal handling (`SIGINT`, `SIGTERM`)
* Low-level file I/O


Project Structure

EV-Telemetry-ECU/
├── Makefile
├── README.md
├── dataset/
│   ├── BatteryDataset.csv
│   └── MotorDataset.csv
├── Inc/
│   ├── logger.h
│   └── shared_types.h
├── Src/
│   ├── bms_node.c
│   ├── central_ecu.c
│   ├── logger.c
│   └── mcu_node.c
└── logging/



## Build & Run

bash
make clean
make all
make run


## Output

bash
logging/Error.log

---

## Note

This is a simulation project built to demonstrate Linux systems programming concepts.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <mqueue.h>
#include "shared_types.h"
#include "logger.h"

#define BMS_QUEUE "/bms_queue"

int alert_pipe_fd = -1;
mqd_t bms_mq;

// Custom POSIX implementation to read a file line by line
int read_line(int fd, char* line) {
    int i = 0;
    char ch;
    while (read(fd, &ch, 1) > 0) {
        if (ch == '\n') break;
        line[i++] = ch;
    }
    line[i] = '\0';
    return i;
}

// Thread 1: Reads data from CSV and sends to Message Queue
void* bms_reader(void* arg) {
    int fd = open("dataset/BatteryDataset.csv", O_RDONLY);
    if (fd == -1) { 
        perror("BMS Dataset open failed"); 
        return NULL; 
    }

    char line[256];
    read_line(fd, line); // Skip the CSV header row

    BMS_Var bms_data;
    while (read_line(fd, line) > 0) {
        char *ptr = strtok(line, ",");
        if(ptr) bms_data.timestamp = atoi(ptr);
        
        ptr = strtok(NULL, ","); if(ptr) bms_data.SOC = atof(ptr);
        ptr = strtok(NULL, ","); if(ptr) bms_data.SOH = atof(ptr);
        ptr = strtok(NULL, ","); if(ptr) bms_data.terminal_voltage = atof(ptr);
        ptr = strtok(NULL, ","); if(ptr) bms_data.battery_current = atof(ptr);

        // Send struct to message queue
        mq_send(bms_mq, (const char*)&bms_data, sizeof(BMS_Var), 0);
        usleep(100000); // 100ms delay to simulate real-time sensor
    }
    close(fd);
    return NULL;
}

// Thread 2: Receives data from Message Queue and evaluates safety logic
void* bms_monitor(void* arg) {
    BMS_Var data;
    char log_msg[128];

    while (mq_receive(bms_mq, (char*)&data, sizeof(BMS_Var), 0) > 0) {
        // Normal operation display
        printf("[BMS Node] Time: %d | SOC: %.2f%% | Voltage: %.2fV\n", 
               data.timestamp, data.SOC, data.terminal_voltage);

        // Fault Logic: Check if SOC is out of safe bounds
        if (data.SOC > 90.0 || data.SOC < 0.01) {
            sprintf(log_msg, "[BMS FAULT] SOC out of range: %.2f%% at T=%d\n", data.SOC, data.timestamp);
            write_log(log_msg);

            // Alert Central ECU via Pipe
            if (alert_pipe_fd != -1) {
                FaultAlert alert;
                strcpy(alert.source, "BMS");
                strcpy(alert.issue, "Critical SOC Boundary Exceeded");
                write(alert_pipe_fd, &alert, sizeof(FaultAlert));
            }
            break; // Stop monitoring on critical failure
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    // Get the pipe write file descriptor passed from the parent process
    if (argc > 1) alert_pipe_fd = atoi(argv[1]);
    
    init_logger();

    // Initialize Message Queue
    struct mq_attr attr = { .mq_flags = 0, .mq_maxmsg = 10, .mq_msgsize = sizeof(BMS_Var), .mq_curmsgs = 0 };
    bms_mq = mq_open(BMS_QUEUE, O_CREAT | O_RDWR, 0644, &attr);
    if (bms_mq == (mqd_t)-1) {
        perror("BMS mq_open failed");
        exit(1);
    }

    // Spawn Threads
    pthread_t reader_tid, monitor_tid;
    pthread_create(&reader_tid, NULL, bms_reader, NULL);
    pthread_create(&monitor_tid, NULL, bms_monitor, NULL);

    // Wait for threads
    pthread_join(reader_tid, NULL);
    pthread_join(monitor_tid, NULL);

    // Cleanup
    mq_close(bms_mq);
    return 0;
}
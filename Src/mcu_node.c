#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <mqueue.h>
#include "shared_types.h"
#include "logger.h"

#define MCU_QUEUE "/mcu_queue"

int alert_pipe_fd = -1;
mqd_t mcu_mq;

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
void* mcu_reader(void* arg) {
    int fd = open("dataset/MotorDataset.csv", O_RDONLY);
    if (fd == -1) { 
        perror("MCU Dataset open failed"); 
        return NULL; 
    }

    char line[256];
    read_line(fd, line); // Skip header

    MotorParameter mcu_data;
    while (read_line(fd, line) > 0) {
        char *ptr = strtok(line, ",");
        if(ptr) mcu_data.timestamp = atoi(ptr);
        
        ptr = strtok(NULL, ","); if(ptr) mcu_data.speed = atof(ptr);
        ptr = strtok(NULL, ","); if(ptr) mcu_data.torque = atof(ptr);
        
        // Skip Flux column in CSV to match our struct
        ptr = strtok(NULL, ","); 
        
        ptr = strtok(NULL, ","); if(ptr) mcu_data.voltage = atof(ptr);
        ptr = strtok(NULL, ","); if(ptr) mcu_data.current = atof(ptr);

        // Send struct to message queue
        mq_send(mcu_mq, (const char*)&mcu_data, sizeof(MotorParameter), 0);
        usleep(100000); // 100ms delay
    }
    close(fd);
    return NULL;
}

// Thread 2: Receives data from Message Queue and evaluates safety logic
void* mcu_monitor(void* arg) {
    MotorParameter data;
    char log_msg[128];

    while (mq_receive(mcu_mq, (char*)&data, sizeof(MotorParameter), 0) > 0) {
        // Normal operation display
        printf("[MCU Node] Time: %d | Motor Speed: %.2f RPM | Torque: %.2f Nm\n", 
               data.timestamp, data.speed, data.torque);

        // Fault Logic: Check if RPM exceeds safe operational limits
        // Based on the dataset, speed normally hovers around 1490-1510. 
        // 1515 RPM is set as our safety threshold trigger.
        if (data.speed > 1515.0) {
            sprintf(log_msg, "[MCU FAULT] Motor overspeed: %.2f RPM at T=%d\n", data.speed, data.timestamp);
            write_log(log_msg);

            // Alert Central ECU via Pipe
            if (alert_pipe_fd != -1) {
                FaultAlert alert;
                strcpy(alert.source, "MCU");
                strcpy(alert.issue, "Motor Overspeed Runaway Detected");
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
    struct mq_attr attr = { .mq_flags = 0, .mq_maxmsg = 10, .mq_msgsize = sizeof(MotorParameter), .mq_curmsgs = 0 };
    mcu_mq = mq_open(MCU_QUEUE, O_CREAT | O_RDWR, 0644, &attr);
    if (mcu_mq == (mqd_t)-1) {
        perror("MCU mq_open failed");
        exit(1);
    }

    // Spawn Threads
    pthread_t reader_tid, monitor_tid;
    pthread_create(&reader_tid, NULL, mcu_reader, NULL);
    pthread_create(&monitor_tid, NULL, mcu_monitor, NULL);

    // Wait for threads
    pthread_join(reader_tid, NULL);
    pthread_join(monitor_tid, NULL);

    // Cleanup
    mq_close(mcu_mq);
    return 0;
}
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <string.h>
#include <mqueue.h>
#include "shared_types.h"
#include "logger.h"

pid_t bms_pid = -1, mcu_pid = -1;
int pipe_fd[2];

// Signal handler for graceful shutdown (Ctrl+C or Faults)
void handle_shutdown(int sig) {
    printf("\n[CENTRAL ECU] Shutdown signal received. Terminating subsystems...\n");
    
    // Send SIGTERM to children if they are running
    if (bms_pid > 0) kill(bms_pid, SIGTERM);
    if (mcu_pid > 0) kill(mcu_pid, SIGTERM);
    
    // Wait for children to exit completely to prevent zombies
    if (bms_pid > 0) waitpid(bms_pid, NULL, 0);
    if (mcu_pid > 0) waitpid(mcu_pid, NULL, 0);
    
    // Cleanup IPC resources
    close(pipe_fd[0]);
    close(pipe_fd[1]);
    close_logger();

    // Ensure message queues are unlinked from the OS
    mq_unlink("/bms_queue");
    mq_unlink("/mcu_queue");
    
    printf("[CENTRAL ECU] System safely powered down.\n");
    exit(0);
}

int main() {
    init_logger();
    write_log(" [SYSTEM START] Central ECU Booting Up \n");

    // 1. Setup Signal Handling
    struct sigaction sa;
    sa.sa_handler = handle_shutdown;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    // 2. Create IPC Pipe for Emergency Alerts from children
    if (pipe(pipe_fd) == -1) {
        perror("Pipe failed");
        exit(1);
    }

    // Convert pipe write descriptor to string so we can pass it to exec
    char pipe_write_str[10];
    sprintf(pipe_write_str, "%d", pipe_fd[1]);

    printf("[CENTRAL ECU] Deploying Subsystems \n");

    // 3. Fork BMS Subsystem Process
    bms_pid = fork();
    if (bms_pid == 0) {
        close(pipe_fd[0]); // Child doesn't read from pipe, only writes
        execl("./bms_node", "bms_node", pipe_write_str, NULL);
        perror("BMS exec failed");
        exit(1);
    }

    // 4. Fork MCU Subsystem Process
    mcu_pid = fork();
    if (mcu_pid == 0) {
        close(pipe_fd[0]); // Child doesn't read from pipe, only writes
        execl("./mcu_node", "mcu_node", pipe_write_str, NULL);
        perror("MCU exec failed");
        exit(1);
    }

    // Parent ECU only reads from the pipe
    close(pipe_fd[1]); 

    printf("[CENTRAL ECU] Subsystems active. Monitoring telemetry pipe\n");

    // 5. Parent Event Loop: Listen for faults on the pipe
    FaultAlert alert;
    while (read(pipe_fd[0], &alert, sizeof(FaultAlert)) > 0) {
        printf("\n[EMERGENCY ALERT from %s]\n", alert.source);
        printf("Issue: %s\n", alert.issue);
        printf("[CENTRAL ECU] Initiating Emergency Shutdown!\n");
        
        char log_msg[128];
        sprintf(log_msg, "[EMERGENCY] %s triggered shutdown: %s\n", alert.source, alert.issue);
        write_log(log_msg);
        
        handle_shutdown(SIGINT); 
    }

    // Standard wait cleanup if we ever break the loop normally
    waitpid(bms_pid, NULL, 0);
    waitpid(mcu_pid, NULL, 0);
    close_logger();
    return 0;
}
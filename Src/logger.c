#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/stat.h>
#include "logger.h"

#define LOG_FILE "logging/Error.log"
#define SEM_NAME "/log_sem"

sem_t *log_sem;

void init_logger() {
    // Create or open a named semaphore for cross-process synchronization
    log_sem = sem_open(SEM_NAME, O_CREAT, 0644, 1);
    if (log_sem == SEM_FAILED) {
        perror("Semaphore initialization failed");
    }
}

void write_log(const char* message) {
    if (log_sem == SEM_FAILED) return;

    // Lock the semaphore before writing to the file
    sem_wait(log_sem); 
    
    // Open file using POSIX syscalls (O_APPEND ensures we add to the end)
    int fd = open(LOG_FILE, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd != -1) {
        write(fd, message, strlen(message));
        close(fd);
    }
    
    // Unlock the semaphore
    sem_post(log_sem); 
}

void close_logger() {
    sem_close(log_sem);
    sem_unlink(SEM_NAME); // Clean up the named semaphore from the system
}
#include "stdio.h"
#include "unistd.h"

int main() {
    printf("INIT: System starting...\n");
    
    while (1) {
        printf("INIT: Spawning bash shell...\n");
        int pid = spawn("/bin/bash");
        
        if (pid < 0) {
            printf("INIT: Failed to spawn bash! Retrying in 3 seconds...\n");
            sleep(3);
            continue;
        }
        
        printf("INIT: Bash spawned with PID %d, waiting for it to exit...\n", pid);
        
        // Wait for the child to exit
        int status = waitpid(pid);
        
        printf("INIT: Bash (PID %d) exited with status %d. Respawning...\n", pid, status);
        sleep(1);
    }
    
    return 0;
}

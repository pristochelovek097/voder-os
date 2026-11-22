#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>

#include "shell_cmds.h"
#include "rtos.h"

char current_dir[256] = "/";

/* Немного настоящей работы, чтобы демо не было пустым: считаем сумму
   (i*i mod p). Результат печатается — его можно сверить. */
static unsigned long burn_cpu(unsigned long rounds) {
    unsigned long acc = 0;
    for (unsigned long i = 1; i <= rounds; i++) {
        acc += (i * i) % 1000003UL;
    }
    return acc;
}

static void demo_high(void *p) {
    (void)p;
    for (int i = 1; i <= 4; i++) {
        unsigned long acc = burn_cpu(400000);
        printf("[high p3] шаг %d/4  acc=%u\n", i, (unsigned)acc);
        vTaskDelay(40);
    }
}

static void demo_mid(void *p) {
    (void)p;
    for (int i = 1; i <= 4; i++) {
        unsigned long acc = burn_cpu(300000);
        printf("[mid  p2] шаг %d/4  acc=%u\n", i, (unsigned)acc);
        vTaskDelay(30);
    }
}

static void demo_low(void *p) {
    (void)p;
    for (int i = 1; i <= 6; i++) {
        unsigned long acc = burn_cpu(200000);
        printf("[low  p1] шаг %d/6  acc=%u\n", i, (unsigned)acc);
        vTaskDelay(20);
    }
}

/* Бенчмарк переключений контекста: просто уступаем CPU N раз */
static void bench_task(void *p) {
    unsigned long n = (unsigned long)p;
    for (unsigned long i = 0; i < n; i++) {
        taskYIELD();
    }
}

void execute_command(char *cmd) {
    if (strlen(cmd) == 0) return;
    
    char *args[16];
    int arg_count = 0;
    
    // Split command by space
    char *p = cmd;
    while (*p && arg_count < 16) {
        while (*p == ' ') p++;
        if (!*p) break;
        args[arg_count++] = p;
        while (*p && *p != ' ') p++;
        if (*p) {
            *p = '\0';
            p++;
        }
    }
    
    if (arg_count == 0) return;
    
    if (strcmp(args[0], "help") == 0) {
        printf("Voder OS built-in commands:\n");
        printf("  help    - show this message\n");
        printf("  ls      - list files (ls -l для подробностей)\n");
        printf("  cd      - change directory\n");
        printf("  cat     - print file content\n");
        printf("  pwd     - print working directory\n");
        printf("  echo    - print arguments\n");
        printf("  uname   - print system information\n");
        printf("  clear   - clear the screen\n");
        printf("  exit    - exit the shell\n");
        shell_print_cmds();
    } else if (strcmp(args[0], "ls") == 0) {
        int long_fmt = 0;
        int path_arg = 1;
        if (arg_count > 1 && strcmp(args[1], "-l") == 0) {
            long_fmt = 1;
            path_arg = 2;
        }

        char target_path[256];
        if (arg_count > path_arg) {
            build_path(current_dir, args[path_arg], target_path);
        } else {
            strcpy(target_path, current_dir);
        }
        
        char buf[64];
        
        // Check if directory exists first
        int ret = listdir(target_path, 0, buf, sizeof(buf));
        if (ret == -1) {
            printf("ls: cannot access '%s': No such file or directory\n", target_path);
            return;
        }
        
        int index = 0;
        int found = 0;
        
        while (listdir(target_path, index++, buf, sizeof(buf)) == 1) {
            if (long_fmt) {
                char child_path[256];
                struct vfs_stat st;
                build_path(target_path, buf, child_path);
                if (stat(child_path, &st) == 0) {
                    char kind = '-';
                    if (st.type == VFS_STAT_DIR) kind = 'd';
                    else if (st.type == 6) kind = 'l'; /* symlink */
                    printf("%c %u %s\n", kind, (unsigned int)st.size, buf);
                } else {
                    printf("? 0 %s\n", buf);
                }
            } else {
                printf("%s  ", buf);
            }
            found++;
        }
        
        if (found > 0 && !long_fmt) {
            printf("\n");
        }
    } else if (strcmp(args[0], "cd") == 0) {
        if (arg_count > 1) {
            if (strcmp(args[1], "/") == 0) {
                strcpy(current_dir, "/");
            } else if (strcmp(args[1], "..") == 0) {
                if (strcmp(current_dir, "/") != 0) {
                    char *last_slash = current_dir;
                    for (char *c = current_dir; *c; c++) {
                        if (*c == '/') last_slash = c;
                    }
                    if (last_slash == current_dir) {
                        strcpy(current_dir, "/");
                    } else {
                        *last_slash = '\0';
                    }
                }
            } else {
                char new_dir[256];
                build_path(current_dir, args[1], new_dir);
                
                // Verify directory exists
                char buf[64];
                if (listdir(new_dir, 0, buf, sizeof(buf)) == -1) {
                    printf("cd: %s: No such file or directory\n", args[1]);
                } else {
                    strcpy(current_dir, new_dir);
                }
            }
        } else {
            strcpy(current_dir, "/");
        }
    } else if (strcmp(args[0], "uname") == 0) {
        printf("VoderOS 0.1.0 x86_64\n");
    } else if (strcmp(args[0], "clear") == 0) {
        clear_screen();
    } else if (strcmp(args[0], "pwd") == 0) {
        printf("%s\n", current_dir);
    } else if (strcmp(args[0], "cat") == 0) {
        if (arg_count < 2) {
            printf("cat: missing operand\n");
            return;
        }
        
        char target_path[256];
        build_path(current_dir, args[1], target_path);
        
        int fd = open(target_path, 0); // 0 = O_RDONLY
        if (fd < 0) {
            printf("cat: %s: No such file or directory\n", args[1]);
            return;
        }
        
        char buf[128];
        long bytes_read;
        while ((bytes_read = read(fd, buf, sizeof(buf))) > 0) {
            for (long i = 0; i < bytes_read; i++) {
                printf("%c", buf[i]);
            }
        }
        printf("\n");
        close(fd);
    } else if (strcmp(args[0], "echo") == 0) {
        for (int i = 1; i < arg_count; i++) {
            printf("%s", args[i]);
            if (i < arg_count - 1) printf(" ");
        }
        printf("\n");
    } else if (strcmp(args[0], "rtos") == 0) {
        printf("--- Voder RTOS: приоритеты + sleep + статистика ---\n");

        /* Фаза 1: три задачи с разными приоритетами и реальной работой */
        rtos_reset();
        unsigned long t0 = uptime_ms();
        xTaskCreate(demo_high, "high", 4096, NULL, 3, NULL);
        xTaskCreate(demo_mid,  "mid",  4096, NULL, 2, NULL);
        xTaskCreate(demo_low,  "low",  4096, NULL, 1, NULL);
        vTaskStartScheduler();
        unsigned long dt = uptime_ms() - t0;

        rtos_stats_t st;
        rtos_get_stats(&st);
        printf("Демо: %u мс, задач %u создано / %u завершено\n",
               (unsigned)dt, st.created, st.finished);
        printf("  yield=%u  переключений=%u  ожиданий=%u\n",
               (unsigned)st.yields, (unsigned)st.switches, (unsigned)st.idle_waits);

        /* Фаза 2: сколько переключений в секунду реально тянет планировщик */
        rtos_reset();
        t0 = uptime_ms();
        xTaskCreate(bench_task, "b1", 4096, (void *)(unsigned long)20000, 1, NULL);
        xTaskCreate(bench_task, "b2", 4096, (void *)(unsigned long)20000, 1, NULL);
        vTaskStartScheduler();
        dt = uptime_ms() - t0;
        rtos_get_stats(&st);

        if (dt == 0) {
            printf("Бенчмарк: %u переключений быстрее 1 мс\n", (unsigned)st.switches);
        } else {
            printf("Бенчмарк: %u переключений за %u мс (~%u тыс/с)\n",
                   (unsigned)st.switches, (unsigned)dt,
                   (unsigned)(st.switches / dt));
        }
    } else if (strcmp(args[0], "exit") == 0) {
        printf("logout\n");
        exit(0);
    } else if (strcmp(args[0], "panic") == 0) {
        printf("Triggering kernel panic...\n");
        volatile int *bad_ptr = (volatile int *)0;
        *bad_ptr = 42; // Page fault!
    } else if (strcmp(args[0], "sh") == 0) {
        if (arg_count < 2) {
            printf("Usage: sh <script.sh>\n");
        } else {
            char target_path[256];
            build_path(current_dir, args[1], target_path);
            int fd = open(target_path, 0); // O_RDONLY
            if (fd < 0) {
                printf("sh: cannot open %s\n", args[1]);
            } else {
                char s_buf[1024];
                long r = read(fd, s_buf, sizeof(s_buf) - 1);
                if (r > 0) {
                    s_buf[r] = '\0';
                            char *line = s_buf;
                            char *next = NULL;
                            while (line && *line) {
                                next = strchr(line, '\n');
                                if (next) *next = '\0';
                                
                                char *ptr = line;
                                while (*ptr == ' ' || *ptr == '\t' || *ptr == '\r') ptr++;
                                
                                if (strlen(ptr) > 0 && ptr[0] != '#') {
                                    execute_command(ptr);
                                }
                                if (next) line = next + 1;
                                else break;
                            }
                }
                close(fd);
            }
        }
    } else if (strcmp(args[0], "gui") == 0) {
        if (arg_count < 6) {
            printf("Usage: gui <x> <y> <w> <h> <color_hex>\n");
        } else {
            extern void draw_rect(unsigned int, unsigned int, unsigned int, unsigned int, unsigned int);
            unsigned int x = atoi(args[1]);
            unsigned int y = atoi(args[2]);
            unsigned int w = atoi(args[3]);
            unsigned int h = atoi(args[4]);
            unsigned int color = 0;
            char *hex = args[5];
            if (hex[0] == '0' && hex[1] == 'x') hex += 2;
            for (int i = 0; hex[i]; i++) {
                color <<= 4;
                if (hex[i] >= '0' && hex[i] <= '9') color |= hex[i] - '0';
                else if (hex[i] >= 'a' && hex[i] <= 'f') color |= hex[i] - 'a' + 10;
                else if (hex[i] >= 'A' && hex[i] <= 'F') color |= hex[i] - 'A' + 10;
            }
            draw_rect(x, y, w, h, color);
        }
    } else if (strcmp(args[0], "ps") == 0) {
        printf("PID   STATE     NAME\n");
        printf("--------------------------------\n");
        int index = 0;
        struct process_info info;
        while ((index = get_process_info(index, &info)) != 0) {
            const char *state_str = "UNKNOWN";
            if (info.state == 0) state_str = "READY";
            else if (info.state == 1) state_str = "RUNNING";
            else if (info.state == 2) state_str = "BLOCKED";
            
            printf("%d\t%s\t%s\n", info.pid, state_str, info.name);
        }
    } else if (shell_dispatch(arg_count, args, current_dir)) {
        // Команда обработана таблицей shell_cmds (head, tail, wc, grep, ...)
    } else {
        // Try to execute it as an ELF file
        char target_path[256];
        build_path(current_dir, args[0], target_path);
        
        int pid = spawn(target_path);
        if (pid > 0) {
            waitpid(pid);
        } else {
            // Try in /bin
            char bin_path[256];
            strcpy(bin_path, "/bin/");
            strcpy(bin_path + 5, args[0]);
            
            pid = spawn(bin_path);
            if (pid > 0) {
                waitpid(pid);
            } else {
                int fd = open(target_path, 0);
                if (fd >= 0) {
                    close(fd);
                    char sh_cmd[512];
                    strcpy(sh_cmd, "sh ");
                    strcpy(sh_cmd + 3, target_path);
                    execute_command(sh_cmd);
                } else {
                    printf("ash: %s: command not found\n", args[0]);
                }
            }
        }
    }
}

int main(void) {
    printf("\nWelcome to Voder OS.\n\n");
    
    char buf[128];
    while (1) {
        printf("root@voder:%s# ", current_dir);
        
        long r = read(STDIN_FILENO, buf, sizeof(buf) - 1);
        if (r > 0) {
            buf[r] = '\0';
            
            // Remove newline
            if (buf[r-1] == '\n') {
                buf[r-1] = '\0';
            }
            
            execute_command(buf);
        }
    }
    
    return 0;
}

// Entry point required by linker
void _start(void) {
    main();
    exit(0);
}

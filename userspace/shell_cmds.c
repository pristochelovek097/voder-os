#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "shell_cmds.h"

/* Максимальный размер файла, который команды читают целиком. */
#define MAX_FILE 32768
#define MAX_PATH 256
#define TREE_MAX_DEPTH 3

static char file_buf[MAX_FILE + 1];

void build_path(const char *cwd, const char *arg, char *out) {
    if (arg[0] == '/') {
        strcpy(out, arg);
        return;
    }
    strcpy(out, cwd);
    if (strcmp(cwd, "/") != 0) {
        strcpy(out + strlen(out), "/");
    }
    strcpy(out + strlen(out), arg);
}

static int is_blank(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static char lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static int read_all(const char *path, char *buf, int cap) {
    int fd = open(path, 0); /* O_RDONLY */
    if (fd < 0) {
        return -1;
    }

    int total = 0;
    while (total < cap) {
        long got = read(fd, buf + total, (size_t)(cap - total));
        if (got <= 0) {
            break;
        }
        total += (int)got;
    }
    close(fd);
    buf[total] = '\0';
    return total;
}

/* Ищет подстроку без strstr(): в ulibc её нет. */
static const char *find_sub(const char *hay, const char *needle, int ignore_case) {
    if (!*needle) {
        return hay;
    }
    for (const char *h = hay; *h; h++) {
        const char *a = h;
        const char *b = needle;
        while (*a && *b) {
            char ca = ignore_case ? lower(*a) : *a;
            char cb = ignore_case ? lower(*b) : *b;
            if (ca != cb) {
                break;
            }
            a++;
            b++;
        }
        if (!*b) {
            return h;
        }
    }
    return NULL;
}

static void print_line(const char *line, int len) {
    for (int i = 0; i < len; i++) {
        putchar(line[i]);
    }
}

/* Разбирает необязательный флаг -n N, возвращает индекс первого не-флага. */
static int parse_count(int argc, char **argv, int *count, const char *cmd) {
    int i = 1;
    if (i < argc && strcmp(argv[i], "-n") == 0) {
        if (i + 1 >= argc) {
            printf("%s: -n требует число\n", cmd);
            return -1;
        }
        int value = atoi(argv[i + 1]);
        if (value <= 0) {
            printf("%s: неверное число строк: %s\n", cmd, argv[i + 1]);
            return -1;
        }
        *count = value;
        i += 2;
    }
    return i;
}

static int cmd_head(int argc, char **argv, const char *cwd) {
    int count = 10;
    int i = parse_count(argc, argv, &count, "head");
    if (i < 0) {
        return 1;
    }
    if (i >= argc) {
        printf("head: не указан файл\n  %s\n", "head [-n N] <file>");
        return 1;
    }

    char path[MAX_PATH];
    build_path(cwd, argv[i], path);

    int len = read_all(path, file_buf, MAX_FILE);
    if (len < 0) {
        printf("head: %s: нет такого файла\n", argv[i]);
        return 1;
    }

    int line = 0;
    int start = 0;
    for (int p = 0; p <= len && line < count; p++) {
        if (p == len || file_buf[p] == '\n') {
            if (p > start || p == len) {
                print_line(file_buf + start, p - start);
                putchar('\n');
                line++;
            }
            start = p + 1;
        }
    }
    return 1;
}

static int cmd_tail(int argc, char **argv, const char *cwd) {
    int count = 10;
    int i = parse_count(argc, argv, &count, "tail");
    if (i < 0) {
        return 1;
    }
    if (i >= argc) {
        printf("tail: не указан файл\n  %s\n", "tail [-n N] <file>");
        return 1;
    }

    char path[MAX_PATH];
    build_path(cwd, argv[i], path);

    int len = read_all(path, file_buf, MAX_FILE);
    if (len < 0) {
        printf("tail: %s: нет такого файла\n", argv[i]);
        return 1;
    }
    if (len == 0) {
        return 1;
    }

    /* Идём с конца и ищем начало нужной строки. */
    int start = len;
    int seen = 0;
    int skip_last_newline = (file_buf[len - 1] == '\n') ? 1 : 0;
    for (int p = len - 1; p >= 0; p--) {
        if (file_buf[p] == '\n' && !(p == len - 1 && skip_last_newline)) {
            seen++;
            if (seen == count) {
                start = p + 1;
                break;
            }
        }
        if (p == 0) {
            start = 0;
        }
    }

    print_line(file_buf + start, len - start);
    if (file_buf[len - 1] != '\n') {
        putchar('\n');
    }
    return 1;
}

static int cmd_wc(int argc, char **argv, const char *cwd) {
    int mode = 0; /* 0 = всё, 'l' строки, 'w' слова, 'c' байты */
    int i = 1;

    if (i < argc && argv[i][0] == '-' && argv[i][1]) {
        char flag = argv[i][1];
        if (flag == 'l' || flag == 'w' || flag == 'c') {
            mode = flag;
            i++;
        } else {
            printf("wc: неизвестный ключ %s\n", argv[i]);
            return 1;
        }
    }
    if (i >= argc) {
        printf("wc: не указан файл\n  %s\n", "wc [-l|-w|-c] <file>");
        return 1;
    }

    char path[MAX_PATH];
    build_path(cwd, argv[i], path);

    int len = read_all(path, file_buf, MAX_FILE);
    if (len < 0) {
        printf("wc: %s: нет такого файла\n", argv[i]);
        return 1;
    }

    int lines = 0;
    int words = 0;
    int in_word = 0;
    for (int p = 0; p < len; p++) {
        char c = file_buf[p];
        if (c == '\n') {
            lines++;
        }
        if (is_blank(c) || c == '\n') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }

    if (mode == 'l') {
        printf("%d\n", lines);
    } else if (mode == 'w') {
        printf("%d\n", words);
    } else if (mode == 'c') {
        printf("%d\n", len);
    } else {
        printf("%d %d %d %s\n", lines, words, len, argv[i]);
    }
    return 1;
}

static int cmd_grep(int argc, char **argv, const char *cwd) {
    int ignore_case = 0;
    int i = 1;

    if (i < argc && strcmp(argv[i], "-i") == 0) {
        ignore_case = 1;
        i++;
    }
    if (i + 1 >= argc) {
        printf("grep: нужен шаблон и файл\n  %s\n", "grep [-i] <pattern> <file>");
        return 1;
    }

    const char *pattern = argv[i];
    char path[MAX_PATH];
    build_path(cwd, argv[i + 1], path);

    int len = read_all(path, file_buf, MAX_FILE);
    if (len < 0) {
        printf("grep: %s: нет такого файла\n", argv[i + 1]);
        return 1;
    }

    int matched = 0;
    int start = 0;
    for (int p = 0; p <= len; p++) {
        if (p == len || file_buf[p] == '\n') {
            char saved = file_buf[p];
            file_buf[p] = '\0';
            if (find_sub(file_buf + start, pattern, ignore_case)) {
                printf("%s\n", file_buf + start);
                matched++;
            }
            file_buf[p] = saved;
            start = p + 1;
        }
    }

    if (matched == 0) {
        /* как в настоящем grep: без совпадений — код возврата 1 */
        return 1;
    }
    return 1;
}

static int cmd_sleep(int argc, char **argv, const char *cwd) {
    (void)cwd;
    if (argc < 2) {
        printf("sleep: не указано время\n  %s\n", "sleep <seconds>");
        return 1;
    }
    int seconds = atoi(argv[1]);
    if (seconds < 0) {
        printf("sleep: неверное время: %s\n", argv[1]);
        return 1;
    }
    sleep((unsigned int)seconds);
    return 1;
}

static int cmd_pid(int argc, char **argv, const char *cwd) {
    (void)argc;
    (void)argv;
    (void)cwd;
    printf("%d\n", getpid());
    return 1;
}

static int cmd_which(int argc, char **argv, const char *cwd) {
    if (argc < 2) {
        printf("which: не указана команда\n  %s\n", "which <command>");
        return 1;
    }

    char path[MAX_PATH];
    strcpy(path, "/bin/");
    strncpy(path + 5, argv[1], MAX_PATH - 6);
    path[MAX_PATH - 1] = '\0';

    int fd = open(path, 0);
    if (fd >= 0) {
        close(fd);
        printf("%s\n", path);
        return 1;
    }

    build_path(cwd, argv[1], path);
    fd = open(path, 0);
    if (fd >= 0) {
        close(fd);
        printf("%s\n", path);
        return 1;
    }

    printf("which: %s: не найдено\n", argv[1]);
    return 1;
}

static void tree_walk(const char *path, int depth) {
    char name[64];

    for (int index = 0; listdir(path, index, name, sizeof(name)) == 1; index++) {
        for (int d = 0; d < depth; d++) {
            printf("  ");
        }
        printf("%s\n", name);

        if (depth + 1 >= TREE_MAX_DEPTH) {
            continue;
        }
        char child[MAX_PATH];
        build_path(path, name, child);
        tree_walk(child, depth + 1);
    }
}

static int cmd_mkdir(int argc, char **argv, const char *cwd) {
    if (argc < 2) {
        printf("mkdir: не указан каталог\n  %s\n", "mkdir <dir>");
        return 1;
    }
    char path[MAX_PATH];
    build_path(cwd, argv[1], path);
    if (mkdir(path) != 0) {
        printf("mkdir: не удалось создать %s\n", argv[1]);
    }
    return 1;
}

static int cmd_rm(int argc, char **argv, const char *cwd) {
    if (argc < 2) {
        printf("rm: не указан файл\n  %s\n", "rm <file|dir>");
        return 1;
    }
    char path[MAX_PATH];
    build_path(cwd, argv[1], path);
    if (unlink(path) != 0) {
        printf("rm: не удалось удалить %s (нет файла или каталог не пуст)\n", argv[1]);
    }
    return 1;
}

static int cmd_stat(int argc, char **argv, const char *cwd) {
    if (argc < 2) {
        printf("stat: не указан файл\n  %s\n", "stat <path>");
        return 1;
    }
    char path[MAX_PATH];
    build_path(cwd, argv[1], path);

    struct vfs_stat st;
    if (stat(path, &st) != 0) {
        printf("stat: %s: нет такого файла\n", argv[1]);
        return 1;
    }

    printf("  файл:   %s\n", path);
    const char *kind = "файл";
    if (st.type == VFS_STAT_DIR) kind = "каталог";
    else if (st.type == 6) kind = "ссылка";
    printf("  тип:    %s\n", kind);
    printf("  размер: %u байт\n", (unsigned int)st.size);
    return 1;
}

static int cmd_uptime(int argc, char **argv, const char *cwd) {
    (void)argc; (void)argv; (void)cwd;
    unsigned long ms = uptime_ms();
    unsigned long sec = ms / 1000;
    unsigned int cs = (unsigned int)((ms % 1000) / 10);
    if (cs < 10) {
        printf("uptime: %u.0%u сек\n", (unsigned int)sec, cs);
    } else {
        printf("uptime: %u.%u сек\n", (unsigned int)sec, cs);
    }
    return 1;
}

static int cmd_reboot(int argc, char **argv, const char *cwd) {
    (void)argc; (void)argv; (void)cwd;
    printf("перезагрузка...\n");
    reboot();
    return 1;
}

static int cmd_tree(int argc, char **argv, const char *cwd) {
    char path[MAX_PATH];
    if (argc > 1) {
        build_path(cwd, argv[1], path);
    } else {
        strcpy(path, cwd);
    }

    char probe[64];
    if (listdir(path, 0, probe, sizeof(probe)) == -1) {
        printf("tree: %s: нет такого каталога\n", path);
        return 1;
    }

    printf("%s\n", path);
    tree_walk(path, 1);
    return 1;
}

const shell_cmd_t shell_cmds[] = {
    { "head",  "head [-n N] <file>",       "первые N строк файла (по умолчанию 10)", cmd_head  },
    { "tail",  "tail [-n N] <file>",       "последние N строк файла",                cmd_tail  },
    { "wc",    "wc [-l|-w|-c] <file>",     "строки, слова и байты в файле",          cmd_wc    },
    { "grep",  "grep [-i] <pattern> <file>", "поиск строк по подстроке",             cmd_grep  },
    { "sleep", "sleep <seconds>",          "пауза на N секунд",                      cmd_sleep },
    { "pid",   "pid",                      "PID текущего процесса",                  cmd_pid   },
    { "which", "which <command>",          "показать путь к программе",              cmd_which },
    { "tree",  "tree [path]",              "дерево каталогов (до 3 уровней)",        cmd_tree  },
    { "mkdir", "mkdir <dir>",              "создать каталог",                        cmd_mkdir },
    { "rm",    "rm <file|dir>",            "удалить файл или пустой каталог",        cmd_rm    },
    { "stat",  "stat <path>",              "тип и размер файла",                     cmd_stat  },
    { "uptime", "uptime",                  "время работы системы",                   cmd_uptime },
    { "reboot", "reboot",                  "перезагрузить машину",                   cmd_reboot },
};

const int shell_cmds_count = (int)(sizeof(shell_cmds) / sizeof(shell_cmds[0]));

int shell_dispatch(int argc, char **argv, const char *cwd) {
    if (argc == 0 || !argv[0]) {
        return 0;
    }
    for (int i = 0; i < shell_cmds_count; i++) {
        if (strcmp(argv[0], shell_cmds[i].name) == 0) {
            shell_cmds[i].fn(argc, argv, cwd);
            return 1;
        }
    }
    return 0;
}

void shell_print_cmds(void) {
    printf("  Дополнительные команды:\n");
    for (int i = 0; i < shell_cmds_count; i++) {
        printf("  %s - %s\n", shell_cmds[i].usage, shell_cmds[i].help);
    }
}

#ifndef SHELL_CMDS_H
#define SHELL_CMDS_H

/*
 * Дополнительные команды шелла Voder OS.
 *
 * Каждая команда — обычная функция вида fn(argc, argv, cwd), где argv[0] —
 * имя команды. Таблица shell_cmds[] используется и для диспетчеризации,
 * и для вывода `help`, чтобы список команд нельзя было забыть обновить.
 */

typedef int (*shell_cmd_fn)(int argc, char **argv, const char *cwd);

typedef struct {
    const char *name;
    const char *usage;
    const char *help;
    shell_cmd_fn fn;
} shell_cmd_t;

extern const shell_cmd_t shell_cmds[];
extern const int shell_cmds_count;

/* Собирает абсолютный путь из cwd и относительного аргумента. */
void build_path(const char *cwd, const char *arg, char *out);

/* Возвращает 1, если команда найдена и выполнена, иначе 0. */
int shell_dispatch(int argc, char **argv, const char *cwd);

/* Печатает секцию `help` для команд из таблицы. */
void shell_print_cmds(void);

#endif /* SHELL_CMDS_H */

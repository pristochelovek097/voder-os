# Voder OS

A Unix-compatible operating system built from scratch, combining design philosophies from FreeBSD and Linux.

## Features

- **Bootloader**: Limine bootloader (BIOS + UEFI, hybrid ISO)
- **Architecture**: x86_64, SMP (до 64 CPU)
- **Kernel**: ELF format, written in C and C++
- **Binary Format**: ELF64 static PIE executables
- **Filesystem**: Simple VFS with basic filesystem support
- **Init System**: Custom init system
- **Standard Library**: Custom libc implementation
- **Security**: NX/DEP, W^X, SMEP (if supported), ASLR (PIE load base + random stack)
- **Memory**: physical manager driven by the bootloader memory map (any RAM size)

## Building

```bash
./build.sh
```

## Running

```bash
./run.sh
```

## Requirements

- GCC cross-compiler (x86_64-elf)
- NASM assembler
- QEMU (for testing)
- xorriso
- make
- firmware (https://rutracker.org/forum/viewtopic.php?t=6947676)

## Shell

Встроенные команды: `help`, `ls`, `cd`, `cat`, `pwd`, `echo`, `uname`, `clear`,
`ps`, `sh`, `gui`, `rtos`, `exit`.

Дополнительный набор (реализован в `userspace/shell_cmds.c`, таблица команд
используется и для диспетчеризации, и для вывода `help`):

| Команда | Что делает |
|---|---|
| `head [-n N] <file>` | первые N строк файла (по умолчанию 10) |
| `tail [-n N] <file>` | последние N строк файла |
| `wc [-l\|-w\|-c] <file>` | строки, слова, байты |
| `grep [-i] <pattern> <file>` | поиск строк по подстроке |
| `sleep <seconds>` | пауза |
| `pid` | PID текущего процесса |
| `which <command>` | путь к программе в `/bin` |
| `tree [path]` | дерево каталогов (до 3 уровней) |
| `mkdir <dir>` | создать каталог |
| `rm <file\|dir>` | удалить файл или пустой каталог |
| `stat <path>` | тип и размер файла |
| `uptime` | время работы системы |
| `reboot` | перезагрузка |

`ls -l` показывает тип и размер каждой записи.

Неизвестная команда сначала пробуется как ELF в текущем каталоге, потом в
`/bin/<cmd>` (spawn + waitpid): так работают `bash`, `fractal` и `sh`.

## Syscalls

| Номер | Имя | Что делает |
|---|---|---|
| 0–14 | `exit … ps` | базовый набор (ввод-вывод, процессы, VFS, framebuffer) |
| 15 | `SYS_MKDIR` | создать каталог |
| 16 | `SYS_UNLINK` | удалить файл или пустой каталог |
| 17 | `SYS_STAT` | метаданные (`struct vfs_stat`) |
| 18 | `SYS_UPTIME` | миллисекунды с загрузки (PIT 100 Гц) |
| 19 | `SYS_REBOOT` | перезагрузка через 8042 |
| 20 | `SYS_CLEAR` | очистка framebuffer-консоли (`fb_clear_screen`) |

## /proc

`/proc` — не декорация: файлы генерируются на каждый `read` в
`kernel/procfs.c`.

| Файл | Содержимое |
|---|---|
| `/proc/version` | версия, реальные `__DATE__`/`__TIME__`, версия компилятора |
| `/proc/cpuinfo` | CPUID: vendor, brand string, family/model/stepping, частоты, флаги |
| `/proc/meminfo` | `MemTotal`/`MemFree`/`MemUsed` из PMM, размер страниц |
| `/proc/uptime` | секунды и сотые доли с момента загрузки (`timer_ticks`) |
| `/proc/smp` | число онлайн-CPU, LAPIC ID, тики LAPIC, результаты параллельной работы |
| `/proc/security` | состояние NX/DEP, SMEP, ASLR и W^X |

Проверка: `cat /proc/cpuinfo`, `cat /proc/meminfo`, `stat /proc/version`,
`cat /proc/smp`, `cat /proc/security`.

## SMP

> **Сейчас по умолчанию выключено.** На реальном BIOS выяснилось, что Limine
> поднимает AP до нашего `kernel_main`, и на некоторых машинах это роняет
> систему ещё до загрузки ядра. В собранной версии `VODER_ENABLE_SMP=0`.
> Код SMP остался и включается сборкой с `-DVODER_ENABLE_SMP=1`.

Загрузчик Limine поднимает все AP; ядро использует `LIMINE_SMP_REQUEST` и
`kernel/smp.c`:

- у каждого CPU свой GDT/TSS, стек и LAPIC (xAPIC), include `kernel/include/smp.h`;
- AP-ы получают `GS` и локальный LAPIC-таймер (~100 Гц), тики видны в
  `/proc/smp`;
- `smp_broadcast(fn, arg)` рассылает работу по IPI (вектор 0x31) и ждёт
  завершения — при старте ядра на AP выполняется тестовая сумма, её результат
  виден в `/proc/smp`;
- планировщик пользовательских процессов пока работает только на BSP: VFS,
  framebuffer и PMM ещё не полностью per-CPU-реentrant, поэтому AP не
  соревнуются за глобальные структуры. Это честный SMP-фундамент, а не
  «полноценная многопроцессорная планировка».

## Безопасность (NX/DEP и ASLR)

- `cpu_init_early()` (`kernel/cpu.c`) проверяет CPUID, включает `EFER.NXE`,
  `CR0.WP` и SMEP (если CPU его поддерживает).
- Пользовательские ELF собираются как **static PIE** (`userspace/user.ld`).
  Ядро выбирает случайный load bias, применяет `R_X86_64_RELATIVE` до перехода
  в ring 3 и выставляет `W^X` по страницам: код R-X, данные RW-NX, стек RW-NX.
- Вершина стека рандомизируется, под стеком остаётся страница-guard.
- Энтропия: RDRAND (если есть), иначе RDTSC + xorshift64*.
- `/proc/security` показывает включённые механизмы.

## Переносимость

- PMM строит bitmap по карте памяти Limine вместо жёстко заданных 16–272 МБ;
  работает с 64 МБ, 1 ГБ, 2 ГБ и UEFI-загрузкой.
- Консоль поддерживает 16/24/32-bpp framebuffer (включая BGR), а при
  отсутствии framebuffer остаётся serial.
- `serial_init()` проверяет наличие COM1 и не зависает в бесконечном ожидании
  на машинах без UART.
- ISO одновременно грузится через BIOS и UEFI (`make iso`); для реального
  железа по-прежнему нужны драйверы накопителей/USB (сейчас только ATA PIO),
  поэтому «любой компьютер» — это про загрузку и память, а не про полный
  набор драйверов.

## RTOS

`rtos` запускает три зелёные задачи с приоритетами 3/2/1 и настоящей работой
(сумма `i*i mod p`, результат печатается). Планировщик в
`userspace/ulibc/src/rtos.c`:

- выбирает задачу с максимальным приоритетом, round-robin внутри приоритета;
- `vTaskDelay` спит по `uptime_ms()`, а не крутит пустой цикл;
- считает `yield`, переключения контекста и простои.

Вторая фаза — бенчмарк: две задачи делают по 20 000 `taskYIELD`, печатается
число переключений и скорость (в QEMU ~1 млн/с).

## Кодировка

Консоль понимает UTF-8: `fb_putchar` собирает многобайтовые последовательности и
мапит кодовые точки в глифы шрифта (`unicode_to_glyph`). Шрифт
`kernel/font8x16.h` генерируется из системного PSF-шрифта с кириллицей:

```bash
python3 tools/genfont.py   # Cyr_a8x16.psfu.gz -> kernel/font8x16.h
```

Раскладка: 0–127 ASCII, 128–191 `U+0410..U+044F`, 192 `Ё`, 193 `ё`.

Backspace стирает клетку целиком через `fb_draw_rect`, а не рисует пробел
(у пробела нет пикселей, поэтому старый символ оставался бы на экране).

## Project Structure

- `kernel/` - Kernel source code
- `libc/` - C standard library
- `userspace/` - User programs (`bash.c` — шелл, `shell_cmds.c` — команды)
- `tools/` - Скрипты сборки и отладки (`embed.py`, `qemu_typer.py`, шрифтовые утилиты)
- `build/` - Build output
- `iso/` - ISO image files
- `j2me/` - Voder OS Mini: Java ME (MIDP 1.0) тетрис/шелл для старых телефонов

`kernel/init_elf.h` генерируется автоматически из `userspace/*.elf` правилом в
Makefile (`tools/embed.py`), вручную его править не нужно.

## License

MIT License

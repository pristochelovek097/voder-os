# Voder OS Mini (Java ME)

MIDlet-набор для старых Java-телефонов (проверено на Samsung C3520 / La Fleur):
**тетрис** и демо-терминал в стиле Voder OS.

## Файлы

- `build/VODER.JAR` — готовый MIDlet (собирается скриптом, в git не входит)
- `build.sh` — сборка
- `src/` — исходники (`VoderMidlet` + экраны отдельными классами)
- `stubs/` — минимальные заглушки `javax.microedition.*` только для компиляции
- `diag/`, `build_diag.sh` — диагностическая сборка (показывает, что падает)
- `hello/`, `build_hello.sh` — минимальный тест, что Java на телефоне жива

Готовые JAR/JAD лежат в `build/` и в репозиторий не попадают (`build/` в
`.gitignore`).

## Сборка

```sh
cd j2me
./build.sh VODER      # build/VODER.JAR + build/VODER.jad
```

Нужны: JDK, `ecj` (`mvn dependency:get -Dartifact=org.eclipse.jdt:ecj:3.26.0`),
ProGuard 6.2.2 (`net.sf.proguard:proguard-base`) и JDK 8 для `rt.jar`.

## Почему сборка такая странная

Старые CLDC-виртуальные машины очень придирчивы. Чтобы JAR запускался на
Samsung C3520, пришлось выполнить все условия сразу:

| требование | как сделано |
|---|---|
| class file version **45.3** (Java 1.1) | `-target 1.4`, затем ProGuard `-target 1.1` |
| **преверификация** (атрибут `StackMap`) | ProGuard `-microedition` |
| имена классов **без `$`** | все экраны — отдельные top-level классы |
| только `StringBuffer` (нет `StringBuilder`) | `-source 1.4` + ручные конкатенации |
| только **MIDP 1.0** API | без `setFullScreenMode` (через try/catch), без `getGameAction` |
| JAR и JAD с одинаковыми именами | JAD генерируется под имя итогового JAR |

Без преверификации простой MIDlet запускается, а всё, где есть циклы,
`switch` и потоки, падает с «Ошибка Java» ещё до старта.

## Управление

Меню: `↑`/`↓` — выбор, `OK` — запуск.

Тетрис:

- `4` / `6` — влево / вправо
- `8` — мягкое падение
- `1` / `3` / `↑` — поворот (со сдвигом у стенки)
- `7` / `9` — мгновенное падение
- `OK` — выход в меню

## Установка на телефон

Перекинуть JAR/JAD по Bluetooth (OBEX), положить в `Phone/Others` и открыть
JAR в файловом менеджере телефона.

## Лицензия

MIT, как и сам Voder OS.

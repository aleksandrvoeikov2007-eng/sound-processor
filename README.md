# Sound Processor

Консольный обработчик WAV-файлов на **C++17**. Программа читает аудиосигнал, применяет последовательность фильтров и сохраняет результат. Также поддерживается генерация синусоидальных, AM- и FM-сигналов без входного файла.

Учебный проект с объектной моделью фильтров, разбором аргументов командной строки, бинарным вводом-выводом и модульными тестами.

**Технологии:** C++17, STL, CMake, Catch2 3.

## Возможности

- Чтение и запись WAV: PCM, моно, 44 100 Гц, 16 бит.
- Изменение амплитуды и нормализация пикового уровня.
- Вставка тишины со сдвигом оставшейся части сигнала.
- Изменение длительности через линейную интерполяцию.
- Сглаживание скользящим средним.
- Генерация синусоиды, амплитудно-модулированного и частотно-модулированного сигналов.
- Применение нескольких фильтров в заданном порядке.
- Сообщения об ошибках аргументов, чтения, записи и конфигурации фильтров.

## Быстрый старт в Ubuntu / WSL

Установите инструменты:

```bash
sudo apt update
sudo apt install build-essential cmake git python3
```

Перейдите в корень проекта — каталог, содержащий `CMakeLists.txt`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/sound_processor
```

Запуск без аргументов выводит справку. Отдельный флаг `--help` не предусмотрен.

Создайте тестовый звук: синусоида 440 Гц длительностью 2 секунды, амплитуда уменьшена вдвое:

```bash
mkdir -p output
./build/sound_processor -o output/tone.wav -f generator sin 440 2000 -f ampl 0.5
```

Ожидаемый результат:

```text
Готово. Записан файл: output/tone.wav (88200 отсчётов, 2 сек)
```

Файл можно открыть в обычном аудиоплеере. Для сборки приложения Catch2 не требуется: если библиотека не найдена, CMake пропускает сборку тестов.

## Командная строка

```text
sound_processor [-i input.wav] [-o output.wav] [-f filter parameters...] ...
```

| Параметр | Назначение |
| --- | --- |
| `-i <path>` | Входной WAV-файл; для генераторов необязателен |
| `-o <path>` | Файл результата; без него результат не сохраняется |
| `-f <name> [parameters...]` | Добавить фильтр в цепочку; можно повторять |

Пути с пробелами заключайте в кавычки. Выходной каталог должен существовать. При совпадении имени выходной файл перезаписывается.

## Фильтры

| Команда после `-f` | Параметры и поведение |
| --- | --- |
| `ampl <factor>` | Умножение амплитуды на коэффициент `>= 0`; выход ограничивается диапазоном 16-битного отсчёта |
| `normalize [peak]` | Нормализация к пиковому уровню от `0` до `1`; по умолчанию `1` |
| `silence <sec\|ms> <start> <end>` | Вставка тишины длительностью `end - start`, начиная с `start`; хвост сдвигается вправо |
| `timestretch <factor>` | Изменение длительности в `factor` раз; коэффициент `> 0` |
| `lowpass <window_size>` | Скользящее среднее; размер окна — положительное нечётное число |
| `generator sin <frequency_hz> <duration_ms>` | Генерация синусоиды |
| `generator am <amplitude> <carrier_hz> <mod_hz> <depth> <duration_ms>` | AM-сигнал; амплитуда и глубина модуляции от `0` до `1` |
| `generator fm <amplitude> <carrier_hz> <mod_hz> <deviation_hz> <duration_ms>` | FM-сигнал; амплитуда от `0` до `1`, частота модуляции `> 0` |

В генераторах длительность задаётся в миллисекундах, частоты — в герцах. Генератор заменяет текущий сигнал; последующие фильтры обрабатывают созданные отсчёты.

## Примеры

Следующие команды выполняются из корня проекта после примера быстрого старта.

Изменить громкость и сгладить сигнал:

```bash
./build/sound_processor -i output/tone.wav -o output/processed.wav -f ampl 0.8 -f lowpass 5
```

Нормализовать пиковый уровень до 90%:

```bash
./build/sound_processor -i output/tone.wav -o output/normalized.wav -f normalize 0.9
```

Вставить 500 мс тишины на отметке 500 мс:

```bash
./build/sound_processor -i output/tone.wav -o output/silence.wav -f silence ms 500 1000
```

Увеличить длительность в полтора раза:

```bash
./build/sound_processor -i output/tone.wav -o output/stretched.wav -f timestretch 1.5
```

Сгенерировать AM- и FM-сигналы:

```bash
./build/sound_processor -o output/am.wav -f generator am 0.5 1000 5 0.5 2000
./build/sound_processor -o output/fm.wav -f generator fm 0.5 1000 5 100 2000
```

## Тестирование

В проекте **79 тестовых случаев Catch2**: 66 исходных и 13 дополнительных проверок крайних случаев. Отдельный интеграционный тест выполняет **208 проверок** командной строки, WAV-файлов и значений отсчётов. Всего CTest запускает **80 тестов**.

| Файл | Проверяемый компонент |
| --- | --- |
| `tests/test_waveform.cpp` | Хранение отсчётов, длительность, индексы, ограничение амплитуды |
| `tests/test_parser.cpp` | Разбор аргументов командной строки |
| `tests/test_filters.cpp` | Фильтры, генераторы и фабричные функции |
| `tests/test_pipeline.cpp` | Последовательная обработка и регистрация фильтров |
| `tests/test_wav_io.cpp` | Чтение и запись WAV |
| `tests/test_regressions.cpp` | Предельные отсчёты, NaN, переполнение размеров, сглаживание |
| `tests/test_cli.py` | CLI, повреждённые WAV и сравнение отсчётов с независимым расчётом |

Для сборки тестов требуется **Catch2 версии 3** с CMake-конфигурацией. Catch2 2 несовместим с используемыми заголовками.

Если Catch2 3 уже установлен и доступен CMake:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSOUND_PROCESSOR_REQUIRE_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure --parallel 4
```

Если библиотека не находится, укажите её префикс установки:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/catch2-install -DSOUND_PROCESSOR_REQUIRE_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`/path/to/catch2-install` нужно заменить фактическим каталогом установки Catch2 3. Официальный проект и инструкции: [Catch2](https://github.com/catchorg/Catch2).

Можно запустить тестовый исполняемый файл напрямую или выбрать группу:

```bash
./build/test_sound_processor
./build/test_sound_processor "[filters]"
./build/test_sound_processor "[parser]"
./build/test_sound_processor "[wav_io]"
```

`SOUND_PROCESSOR_REQUIRE_TESTS=ON` запрещает конфигурацию без Catch2 3: набор тестов не будет молча пропущен. Для сборки только приложения можно указать `-DBUILD_TESTING=OFF` без этого требования.

Пример установки Catch2 3 из исходников в Ubuntu / WSL (из каталога проекта):

```bash
git clone --depth 1 --branch v3.7.1 https://github.com/catchorg/Catch2.git ../Catch2
cmake -S ../Catch2 -B ../Catch2-build -DCMAKE_BUILD_TYPE=Release -DCATCH_BUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build ../Catch2-build --parallel
cmake --install ../Catch2-build
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/.local" -DSOUND_PROCESSOR_REQUIRE_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure --parallel 4
```

Проверка с AddressSanitizer и UndefinedBehaviorSanitizer (GCC / Clang):

```bash
cmake -S . -B build-sanitized -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$HOME/.local" -DSOUND_PROCESSOR_REQUIRE_TESTS=ON -DSOUND_PROCESSOR_SANITIZERS=ON
cmake --build build-sanitized --parallel
ctest --test-dir build-sanitized --output-on-failure --parallel 4
```

Дополнительно включена проверка преобразований вещественных чисел в целые. Результаты выполненной проверки и её ограничения описаны в [docs/verification.md](docs/verification.md).

## Сборка в Windows

Можно использовать MSYS2 / MinGW-w64 с GCC и CMake. В терминале соответствующего окружения:

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/sound_processor.exe
```

Для тестов Catch2 3 должен быть собран совместимым компилятором и найден CMake. Текущие флаги предупреждений в `CMakeLists.txt` рассчитаны на GCC/Clang; сборка MSVC отдельно не настроена.

## Устройство проекта

Обработка проходит через четыре основных компонента:

1. `ArgsParser` разбирает аргументы и создаёт описания фильтров.
2. `CmdLineArgs2PipelineConverter` создаёт фильтры через реестр фабричных функций.
3. `Pipeline` владеет фильтрами через `std::unique_ptr` и последовательно применяет их к `Waveform`.
4. `WavReader` и `WavWriter` загружают и сохраняют отсчёты, а `Application` связывает этапы обработки.

Фильтры реализуют общий интерфейс `IFilter`, поэтому цепочка работает без привязки к конкретным реализациям.

| Каталог / файл | Содержимое |
| --- | --- |
| `include/` | Заголовочные файлы и интерфейсы |
| `src/` | Реализация приложения и фильтров |
| `tests/` | Модульные тесты Catch2 |
| `CMakeLists.txt` | Сборка приложения и тестов |
| `.gitignore` | Исключения для результатов сборки и локальных файлов |
| `.gitattributes` | Правила обработки текстовых и бинарных файлов в Git |

## Ограничения

- Поддерживается WAV PCM: один канал, 44 100 Гц, 16 бит. MP3, FLAC, стерео и другие частоты не поддерживаются.
- Чтение рассчитано на последовательность чанков `RIFF/WAVE`, `fmt`, `data`; произвольные дополнительные чанки между `fmt` и `data` не обрабатываются.
- Сигнал целиком загружается в память.
- `timestretch` использует передискретизацию с линейной интерполяцией: вместе с длительностью изменяется высота звука.
- `lowpass` — простое сглаживание скользящим средним, а не фильтр с заданной частотой среза.
- Это учебная реализация обработки файлов; работа в реальном времени не предусмотрена.

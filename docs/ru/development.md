# Для разработчиков

[← Содержание](README.md)

## Сборка

Нужны:

* CMake 3.16 или новее;
* компилятор C++17 с `std::filesystem`: MSVC 2019+, GCC 9+, Clang 9+ или MinGW-w64 с GCC 9+;
* для приложения — Qt 6 (Widgets) или Qt 5.15. Без Qt собирается только программа командной строки.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Если CMake не находит Qt, укажите путь к нему:

```
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
```

Если Qt не найден, CMake пишет предупреждение и собирает только `dag2drawio`.
Чтобы собрать без приложения намеренно, укажите `-DDAG2DRAWIO_BUILD_GUI=OFF`.

### Где взять Qt

* Linux: `sudo apt install qt6-base-dev` (Debian, Ubuntu), `dnf install qt6-qtbase-devel` (Fedora).
* macOS: `brew install qt`.
* Windows: [онлайн-установщик Qt](https://www.qt.io/download-qt-installer-oss)
  или `pip install aqtinstall` и `aqt install-qt windows desktop 6.8.3 win64_msvc2022_64`.
  Нужен только модуль qtbase.

### Параметры CMake

| Параметр | По умолчанию | Что делает |
|---|---|---|
| `DAG2DRAWIO_BUILD_GUI` | `ON` | Собирать приложение на Qt |
| `DAG2DRAWIO_BUILD_TESTS` | `ON` | Собирать тесты |
| `DAG2DRAWIO_STATIC_RUNTIME` | `ON` | Статически подключать библиотеку C++ к программе командной строки (один файл без зависимостей) |
| `DAG2DRAWIO_DEPLOY_QT` | `ON` | При `cmake --install` копировать Qt рядом с приложением (windeployqt в Windows, macdeployqt в macOS) |
| `DAG2DRAWIO_WIN_RESOURCES` | `ON` | Значок и сведения о версии в exe (Windows) |

### Установка и пакеты

```
cmake --install build --config Release --prefix dist
cd build && cpack -G "TGZ;DEB"      # Linux
```

Установщик Windows собирается [Inno Setup 6](https://jrsoftware.org/isinfo.php) из папки `dist`:

```
iscc /DAppVersion=1.0.0 /DArch=x64 /DSourceDir=%CD%\dist packaging\windows\dag2drawio.iss
```

## Устройство кода

```
src/core/   ядро: разбор SQL и Python, граф, раскладка, вывод (без Qt и сторонних библиотек)
src/cli/    программа командной строки
src/gui/    приложение на Qt Widgets
tests/      модульные тесты (без библиотек для тестов)
examples/   примеры проектов Airflow, Prefect, Dagster, dbt и SQL
resources/  значки, файл .desktop, ресурсы Windows
packaging/  установщик Windows
docs/       документация, примеры схем, снимки экрана
```

| Файл | Что делает |
|---|---|
| `src/core/sql.cpp` | Лексер SQL, разбор запросов, таблицы-источники и таблицы-цели, dbt |
| `src/core/python.cpp` | Токенизатор и парсер Python, символьный интерпретатор (DAG, задачи, зависимости) |
| `src/core/app.cpp` | Поиск файлов, режимы, сборка графа из результатов разбора |
| `src/core/graph.cpp` | Граф: узлы, связи, вложенность |
| `src/core/layout.cpp` | Слоистая раскладка (Sugiyama) с уменьшением пересечений |
| `src/core/render.cpp` | Вывод в draw.io, Mermaid и JSON, палитра |
| `src/cli/main.cpp` | Разбор параметров командной строки |
| `src/gui/mainwindow.cpp` | Главное окно, настройки, фоновый запуск, самопроверка |
| `src/gui/diagramview.cpp` | Предпросмотр схемы на QGraphicsView |
| `src/gui/i18n.cpp` | Перевод интерфейса на русский |

### Как работает разбор Python

1. Токенизатор учитывает отступы, строки (в т. ч. f-строки и тройные кавычки), скобки и продолжения строк.
2. Парсер строит дерево инструкций и выражений. Если инструкцию не удалось разобрать,
   она пропускается, и разбор продолжается со следующей.
3. Интерпретатор проходит по дереву и вычисляет значения: строки, числа, списки, словари,
   задачи, DAG, группы, функции. Неизвестное значение (импорт, вызов чужой функции, чтение файла)
   становится «неизвестным», и это не ошибка.
4. Вызовы с `task_id=`, декораторы `@task`, `@op`, `@asset`, операторы `>>` и `<<`, `chain` и
   передача результатов между задачами превращаются в задачи и зависимости.

Код пользователя никогда не импортируется и не выполняется. Это главное правило проекта.

### Перевод интерфейса

Все строки интерфейса пишутся по-английски через функцию `L("...")`. Русский перевод —
в таблице в `src/gui/i18n.cpp`. Чтобы добавить строку, допишите пару
`add("English", "Русский");`. Строки без перевода показываются по-английски.

## Тесты

* `dag2drawio_tests` — модульные тесты ядра. Большинство тестов передают маленький пример кода
  в `analyzePython` или `analyzeSql` и проверяют результат.
* `examples`, `examples_split`, `mode_sql`, `mode_dag` — запуск программы на папке `examples`.
* `gui_selftest` — приложение строит схемы во всех режимах без окна
  (`QT_QPA_PLATFORM=offscreen`), рисует каждую страницу и проверяет поиск.

Снимки экрана для документации делает та же самопроверка:

```
set QT_QPA_PLATFORM=offscreen
set D2D_SCREENSHOT_DIR=C:\shots
set D2D_SCREENSHOT_SELECT=dag:sales_etl/t:build_sales_mart
set D2D_SCREENSHOT_SELECT_SQL=tbl:core.users
dag2drawio-gui --lang ru --self-test C:\shots\out.drawio examples
```

## Правила

* Только C++17 и стандартная библиотека в ядре. Qt — только в `src/gui`.
* Не выполнять и не импортировать код пользователя.
* Не обращаться к сети.
* На каждое изменение разбора — тест в `tests/test_main.cpp`.
* Если меняется схема, запустите программу на `examples/`, откройте результат в draw.io и
  обновите `docs/examples.drawio`.
* Форматирование — `clang-format` (настройки в `.clang-format`).

## Выпуск версии

1. Поменяйте версию в `CMakeLists.txt` и добавьте раздел в `CHANGELOG.md`.
2. Сделайте коммит и отправьте метку: `git tag v1.2.3` и `git push origin v1.2.3`.
3. Workflow `release` соберёт установщики, архивы и пакеты для Windows, Linux и macOS
   и создаст релиз на GitHub с описанием из `CHANGELOG.md`.

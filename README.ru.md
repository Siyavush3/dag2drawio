<p align="center"><img src="docs/logo.png" width="96" alt="логотип dag2drawio"></p>

<h1 align="center">dag2drawio</h1>

<p align="center">
Превращает SQL-скрипты и Python DAG (Airflow, Prefect, Dagster, dbt) в редактируемые схемы <a href="https://www.drawio.com/">draw.io</a>.<br>
Работает офлайн. Без API. Без Python. Один небольшой exe.
</p>

<p align="center">
<a href="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml"><img src="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Siyavush3/dag2drawio/releases/latest"><img src="https://img.shields.io/github/v/release/Siyavush3/dag2drawio" alt="Релиз"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Русский</b></p>

---

## Что делает

Укажите папку с кодом пайплайнов. dag2drawio прочитает файлы и запишет один
файл `.drawio`. Его можно открыть в draw.io / diagrams.net, VS Code (расширение
Draw.io Integration), Confluence или Obsidian и править вручную.

* **Python DAG.** Находит DAG, задачи, группы задач и зависимости между ними.
  Показывает связи между DAG (сенсоры, триггеры, датасеты).
* **SQL.** Строит происхождение данных на уровне таблиц: какой запрос из каких
  таблиц читает и в какие пишет.
* **Вместе.** Если задача выполняет SQL (`sql=...`, `query=...`, файл `.sql` из
  `template_searchpath`), задача связывается с таблицами, которые она читает и пишет.

Пример результата: [открыть `docs/examples.drawio` в diagrams.net](https://app.diagrams.net/#Uhttps%3A%2F%2Fraw.githubusercontent.com%2FSiyavush3%2Fdag2drawio%2Fmain%2Fdocs%2Fexamples.drawio)
(схема построена по папке [`examples`](examples)).

## Почему это безопасно и легко

* **Код не выполняется.** Python разбирается и интерпретируется символьно.
  Файлы DAG не импортируются и не запускаются, Airflow и база данных не нужны.
* **Данные не уходят с компьютера.** Нет сетевых запросов, телеметрии и ключей API.
* **Мало весит.** Чистый C++17 без сторонних библиотек. Exe около 1,5 МБ.
  Обычный проект занимает 10–30 МБ памяти, поэтому хватит любого ПК с 4 ГБ ОЗУ.
  Поддерживаются Windows 7 SP1+ x86/x64, Linux x64 и macOS.

## Установка

Скачайте файл из [последнего релиза](https://github.com/Siyavush3/dag2drawio/releases/latest):

| Система | Файл | Примечание |
|---|---|---|
| Windows | `dag2drawio-<версия>-setup-x64.exe` | Установщик. Ярлык в меню «Пуск», по желанию добавление в PATH и пункт «Документировать в dag2drawio» в контекстном меню папки. Права администратора не нужны. |
| Windows (32 бита) | `dag2drawio-<версия>-setup-x86.exe` | Тот же установщик для старых 32-битных систем. |
| Windows без установки | `dag2drawio-<версия>-win64.zip` / `-win32.zip` | Распакуйте и запустите. |
| Debian / Ubuntu | `dag2drawio_<версия>_amd64.deb` | `sudo apt install ./dag2drawio_<версия>_amd64.deb` |
| Другой Linux | `dag2drawio-<версия>-Linux.tar.gz` | Распакуйте, программа в `bin/`. Также приложен отдельный файл `dag2drawio-linux-x64`. |
| macOS | `dag2drawio-<версия>-Darwin.tar.gz` | Распакуйте, программа в `bin/`. |

Сборки для Windows уже содержат среду выполнения. Visual C++ Redistributable ставить не нужно.

## Использование

### Приложение для Windows

Запустите **dag2drawio** из меню «Пуск». Выберите папку (или перетащите её в
окно), нажмите **Создать схему**, затем **Открыть схему**. Можно также нажать правой
кнопкой на папку в Проводнике и выбрать **Документировать в dag2drawio**.
Язык интерфейса (русский или английский) берётся из настроек Windows.

### Командная строка

```
dag2drawio ./airflow/dags                  # создаст dags.drawio рядом с папкой
dag2drawio dags/ sql/ -o docs/pipelines.drawio
dag2drawio --split dags/                   # отдельная страница на каждый DAG
dag2drawio --sql-only --group-sql file -d TB warehouse/
dag2drawio -f mermaid dags/ -o -           # Mermaid в stdout (для Markdown)
dag2drawio -f json dags/ -o graph.json     # граф в JSON
```

| Параметр | Значение |
|---|---|
| `-o, --output FILE` | Файл результата. `-` выводит в stdout. По умолчанию `<имя-входа>.drawio`. |
| `-f, --format` | `drawio` (по умолчанию), `mermaid` или `json`. |
| `-d, --direction` | `LR` (слева направо, по умолчанию) или `TB` (сверху вниз). |
| `--split` | Отдельная страница на каждый DAG. По умолчанию все DAG на одной странице. |
| `--group-sql MODE` | Группировать таблицы по `schema` (по умолчанию), `file` или `none`. |
| `--sql-only`, `--python-only` | Анализировать только один вид файлов. |
| `--all-python` | Разбирать все файлы `.py`. По умолчанию только файлы, где есть airflow, prefect, dagster, `DAG(` или `@task`. |
| `-x, --exclude PATTERN` | Пропустить пути, которые содержат текст или подходят под маску `*` `?`. Можно повторять. |
| `--no-task-sql` | Не связывать SQL задач с таблицами. |
| `--no-queries` | Не показывать `SELECT`, которые ничего не записывают. |
| `--edge-labels` | Подписывать тип запроса (INSERT, MERGE, ...) на связях SQL. |
| `--no-legend` | Не добавлять легенду. |
| `-q`, `-v`, `-h` | Тихий режим, версия, справка. |

Папки `.git`, `venv`, `node_modules`, `target`, `dbt_packages` и подобные пропускаются.

### Обновление схем в CI

```yaml
- name: Document pipelines
  run: |
    curl -sLo dag2drawio https://github.com/Siyavush3/dag2drawio/releases/latest/download/dag2drawio-linux-x64
    chmod +x dag2drawio
    ./dag2drawio dags/ sql/ -o docs/pipelines.drawio
```

## Что распознаётся

**Airflow**
* `DAG(...)`, `with DAG(...)`, `@dag`; `schedule`, `schedule_interval`, `tags`, `description`, `template_searchpath`.
* Любой оператор с `task_id=`, `@task`, `@task.bash`, `@task.virtualenv` и другие формы `@task.*`.
* `>>`, `<<`, списки с обеих сторон, `set_upstream`, `set_downstream`, `chain`, `chain_linear`, `cross_downstream`.
* `TaskGroup` (через `with` и декоратор `@task_group`), вложенные группы.
* `.override(task_id=...)`, `.partial(...).expand(...)` (показываются как mapped-задачи).
* Циклы по спискам, `range`, `enumerate`, `zip`, `dict.items()`; f-строки; функции, которые создают задачи.
* `ExternalTaskSensor`, `ExternalTaskMarker`, `TriggerDagRunOperator`: пунктирные связи между DAG.
* Datasets / Assets: `outlets=`, `inlets=`, `schedule=[Dataset(...)]`.
* SQL из `sql=`, `query=`, `bql=`, файлов `.sql` (рядом с DAG, в `sql/` или `template_searchpath`).

**Prefect**: `@flow`, `@task`, вызовы, `.submit()`, `.map()`, `wait_for=`, передача данных через переменные.

**Dagster**: `@op`, `@job`, `@graph`, `@asset` (зависимости из параметров и `deps=`).

**dbt**: `ref()`, `source()`, `config(materialized=...)`, `this`, snapshots. Блоки Jinja и макросы пропускаются.

**SQL**: `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `MERGE`, `CREATE TABLE/VIEW ... AS`,
`SELECT INTO`, `COPY`, `LOAD`, `INSERT ALL`, `ALTER ... RENAME`, `CLONE`, `LIKE`, CTE,
подзапросы, временные таблицы, `GO` и `UPDATE alias FROM` из T-SQL. Диалекты:
PostgreSQL, MySQL, SQL Server, Oracle, Snowflake, BigQuery, Redshift, ClickHouse,
Hive / Spark SQL, Teradata, Greenplum и другие с похожим синтаксисом.
Комментарии, строки и имена в кавычках (`"x"`, `` `x` ``, `[x]`) обрабатываются.

### Ограничения

dag2drawio не запускает код. Задачи, которые строятся из данных, известных только
во время работы (запрос к базе, ответ API, переменная окружения), увидеть нельзя.
Динамический SQL, который собирается из строк во время работы, не разбирается.
Происхождение на уровне колонок не поддерживается. Если чего-то не хватает,
[создайте issue](https://github.com/Siyavush3/dag2drawio/issues) с небольшим примером.

## Схема

* Каждый DAG — контейнер. Группы задач — вложенные контейнеры.
* Цвет показывает вид задачи: сенсор, SQL, Python, Bash, перенос данных, триггер, mapped.
* Таблицы окрашены по роли: источник (только чтение), промежуточная, итоговая (только запись).
* При наведении на фигуру видно файл и строку, оператор и SQL.
* У каждой фигуры есть атрибуты `kind` и `defined_in`. Их видно в draw.io
  через «Edit Data», по ним работает поиск.
* Раскладка слоистая (Sugiyama) с уменьшением пересечений. После этого любые
  элементы можно двигать, draw.io сохраняет связи.

## Сборка из исходников

Нужны CMake 3.16+ и компилятор C++17 (MSVC 2019+, GCC 8+, Clang 7+, MinGW-w64).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
cmake --install build --prefix ./dist      # или: cd build && cpack
```

Параметры CMake: `DAG2DRAWIO_BUILD_TESTS`, `DAG2DRAWIO_BUILD_GUI` (Windows),
`DAG2DRAWIO_STATIC_RUNTIME`, `DAG2DRAWIO_WIN_RESOURCES`. Все включены по умолчанию.

Установщик для Windows собирается в [Inno Setup 6](https://jrsoftware.org/isinfo.php):

```
iscc /DAppVersion=1.0.0 /DArch=x64 /DSourceDir=dist packaging\windows\dag2drawio.iss
```

## Участие

Больше всего помогают сообщения об ошибках с небольшим примером кода. См.
[CONTRIBUTING.md](CONTRIBUTING.md).

## Лицензия

[MIT](LICENSE)

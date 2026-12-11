<p align="center"><img src="docs/logo.png" width="96" alt="логотип dag2drawio"></p>

<h1 align="center">dag2drawio</h1>

<p align="center">
Превращает SQL-скрипты и Python DAG (Airflow, Prefect, Dagster, dbt) в редактируемые схемы <a href="https://www.drawio.com/">draw.io</a>.<br>
Работает офлайн. Без API. Без Python. Приложение и небольшая программа командной строки.
</p>

<p align="center">
<a href="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml"><img src="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Siyavush3/dag2drawio/releases/latest"><img src="https://img.shields.io/github/v/release/Siyavush3/dag2drawio" alt="Релиз"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Русский</b></p>

---

![Окно dag2drawio](docs/images/app-ru-dag.png)

**Подробная документация: [docs/ru](docs/ru/README.md)** — установка, работа в приложении,
режимы, командная строка, что распознаётся, как читать схему, вопросы и проблемы.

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
* **Код внутри задач.** Программа заходит в функции, которые выполняет задача: SQL,
  переданный в `cursor.execute(...)` или любой другой вызов, файл `.sql`, открытый через
  `open()`, топики Kafka и S3.
* **Обзор потоков данных.** Если DAG два или больше, первая страница показывает каждый DAG
  одним блоком между таблицами, топиками Kafka и S3, которые он читает и пишет:
  `Kafka → DAG → S3 → DAG → таблицы → DAG → витрина`.

Вы выбираете, что документировать:

| Режим | Что на схеме | Командная строка |
|---|---|---|
| **DAG и SQL** | Страницы с DAG и страница происхождения данных SQL; задачи связаны со своими таблицами | по умолчанию, `--mode all` |
| **Только SQL** | Происхождение таблиц из файлов `.sql` и из SQL внутри задач. Без DAG. | `--sql-only` |
| **Только DAG** | Задачи, группы, зависимости, связи между DAG. Без таблиц. | `--dag-only` |

Подробнее — в разделе [Режимы](docs/ru/modes.md).

Посмотрите результат: [открыть `docs/examples.drawio` в diagrams.net](https://app.diagrams.net/#Uhttps%3A%2F%2Fraw.githubusercontent.com%2FSiyavush3%2Fdag2drawio%2Fmain%2Fdocs%2Fexamples.drawio)
(схема сделана из папки [`examples`](examples)).

## Почему это безопасно и легко

* **Ничего не запускается.** Код Python разбирается и интерпретируется символьно.
  Файлы DAG не импортируются и не выполняются, поэтому Airflow и база данных не нужны.
* **Ничего не уходит с компьютера.** Нет сетевых запросов, телеметрии, ключей API.
* **Легко.** Ядро написано на C++17 без сторонних библиотек, приложение — на Qt.
  Обычному проекту нужно около 30 МБ памяти, проекту на 3 000 задач — около 140 МБ.
  Хватит любого компьютера с 4 ГБ ОЗУ.

## Установка

Скачайте файл из [последнего релиза](https://github.com/Siyavush3/dag2drawio/releases/latest):

| Система | Файл | Примечания |
|---|---|---|
| Windows 10/11, 64 бита | `dag2drawio-<версия>-setup-x64.exe` | Установщик: приложение и программа командной строки. По желанию — путь в PATH и пункт «Документировать в dag2drawio» в меню папок. Права администратора не нужны. |
| Windows 7/8/10, 32 бита | `dag2drawio-<версия>-setup-x86.exe` | То же приложение на Qt 5.15 для старых систем. |
| Windows без установки | `dag2drawio-<версия>-win64.zip` / `-win32.zip` | Распакуйте и запустите `bin\dag2drawio-gui.exe`. |
| Debian / Ubuntu 22.04+ | `dag2drawio_<версия>_amd64.deb` | `sudo apt install ./dag2drawio_<версия>_amd64.deb` |
| Другой Linux | `dag2drawio-<версия>-Linux.tar.gz` | Приложению нужен Qt 6 из вашего дистрибутива. |
| Linux, только командная строка | `dag2drawio-linux-x64` | Один файл. |
| macOS 12+ | `dag2drawio-<версия>-Darwin.tar.gz` | `dag2drawio.app` и программа командной строки. Intel и Apple Silicon. |

В сборках для Windows уже есть Qt и всё остальное. Ничего дополнительно ставить не нужно.
Подробнее — в разделе [Установка](docs/ru/install.md).

## Использование

### Приложение

1. Запустите **dag2drawio**. Перетащите папки или файлы в окно или нажмите **Добавить папку...**.
2. Выберите, что документировать: DAG и SQL, только SQL или только DAG.
3. Нажмите **Создать схему** (F5). Схема появится в окне и сохранится в файл `.drawio`.
4. Нажмите на фигуру, чтобы увидеть файл и строку, связи и SQL. Поиск — Ctrl+F.
5. Нажмите **Открыть в draw.io**, чтобы править схему, или **Сохранить PNG...** для картинки.

Интерфейс на русском и английском (**Вид → Язык**). Также можно нажать правой кнопкой
на папку в Проводнике и выбрать **Документировать в dag2drawio**.
Подробнее — в разделе [Приложение](docs/ru/app.md).

### Командная строка

```
dag2drawio ./airflow/dags                  # запишет dags.drawio
dag2drawio dags/ sql/ -o docs/pipelines.drawio
dag2drawio --sql-only --group-sql file -d TB warehouse/
dag2drawio --dag-only --split dags/        # только DAG, каждый на своей странице
dag2drawio -f mermaid dags/ -o -           # Mermaid в консоль (для Markdown)
dag2drawio -f json dags/ -o graph.json     # граф в JSON
```

| Параметр | Значение |
|---|---|
| `-o, --output ФАЙЛ` | Файл результата. `-` — вывод в консоль. По умолчанию `<имя-входа>.drawio`. |
| `-f, --format` | `drawio` (по умолчанию), `mermaid` или `json`. |
| `-m, --mode РЕЖИМ` | `all` (по умолчанию), `sql` или `dag`. |
| `--sql-only`, `--dag-only` | Короткие формы `--mode sql` и `--mode dag`. |
| `--task-sql`, `--no-task-sql` | Использовать или не использовать SQL задач. По умолчанию включено в режимах `all` и `sql`; в режиме `dag` `--task-sql` показывает таблицы рядом с задачами. |
| `-d, --direction` | `LR` (слева направо, по умолчанию) или `TB` (сверху вниз). |
| `--split` | Каждый DAG на отдельной странице. По умолчанию все DAG на одной странице. |
| `--no-flow` | Без страницы «Потоки данных» (каждый DAG одним блоком между данными, которые он читает и пишет). |
| `--keep-temp-tables` | Показывать технические копии (`x_tmp`, `x_tmp_local`, `x_local`...) отдельными таблицами. По умолчанию они показываются как `x`. |
| `--group-sql РЕЖИМ` | Группировать таблицы по `schema` (по умолчанию), `file` или `none`. |
| `--all-python` | Разбирать все файлы `.py`. По умолчанию — только файлы, где есть airflow, prefect, dagster, `DAG(` или `@task`. |
| `-x, --exclude ШАБЛОН` | Пропустить пути, которые содержат текст или подходят под маску `*` `?`. Можно повторять. |
| `--no-queries` | Не показывать `SELECT`, которые ничего не пишут. |
| `--edge-labels` | Подписывать тип запроса (INSERT, MERGE, ...) на связях SQL. |
| `--no-legend` | Не добавлять легенду. |
| `-q`, `-v`, `-h` | Тихий режим, версия, справка. |

Папки `.git`, `venv`, `node_modules`, `target`, `dbt_packages` и подобные пропускаются.
Подробнее, с примерами для CI — в разделе [Командная строка](docs/ru/cli.md).

### Схемы в CI

```yaml
- name: Document pipelines
  run: |
    curl -sLo dag2drawio https://github.com/Siyavush3/dag2drawio/releases/latest/download/dag2drawio-linux-x64
    chmod +x dag2drawio
    ./dag2drawio --dag-only --split dags/ -o docs/dags.drawio
    ./dag2drawio --sql-only sql/ dags/ -o docs/lineage.drawio
```

## Что распознаётся

**Airflow**
* `DAG(...)`, `with DAG(...)`, `@dag`; `schedule`, `schedule_interval`, `tags`, `description`, `template_searchpath`.
* Любой вызов оператора с `task_id=`, `@task`, `@task.bash`, `@task.virtualenv` и другие `@task.*`.
* `>>`, `<<`, списки с обеих сторон, `set_upstream`, `set_downstream`, `chain`, `chain_linear`, `cross_downstream`.
* `TaskGroup` (через `with` и декоратор `@task_group`), вложенные группы.
* `.override(task_id=...)`, `.partial(...).expand(...)` (показываются как mapped-задачи).
* Циклы по спискам, `range`, `enumerate`, `zip`, `dict.items()`, ключам словаря; f-строки с любыми выражениями (`f"{dag.dag_id}_load"`), `str.format`, форматирование через `%`, срезы, методы строк; `__file__`, `os.path` и `pathlib`; функции, которые создают задачи.
* Код, который выполняет задача (тело `@task`, `python_callable=`, вызываемые ими функции): SQL в любом вызове, файлы `.sql`, прочитанные через `open()` / `Path.read_text()`, топики Kafka (`topic=`), S3 (`s3://`, вызовы `*_s3`), переносы `<A>To<B>Operator`. Имя DAG вида `KAFKA2S3_x` или `s3_to_ch_x` дополняет то, чего не видно в коде.
* `ExternalTaskSensor`, `ExternalTaskMarker`, `TriggerDagRunOperator`: пунктирные связи между DAG.
* Datasets / Assets: `outlets=`, `inlets=`, `schedule=[Dataset(...)]`.
* SQL из `sql=`, `query=`, `bql=`, файлов `.sql` (рядом с DAG, в `sql/` или в `template_searchpath`).

**Prefect**: `@flow`, `@task`, вызовы, `.submit()`, `.map()`, `wait_for=`, передача данных через переменные.

**Dagster**: `@op`, `@job`, `@graph`, `@asset` (зависимости из параметров и `deps=`).

**dbt**: `ref()`, `source()`, `config(materialized=...)`, `this`, снапшоты. Блоки Jinja и макросы пропускаются.

**SQL**: `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `MERGE`, `CREATE TABLE/VIEW ... AS`,
`SELECT INTO`, `COPY`, `LOAD`, `INSERT ALL`, `ALTER ... RENAME`, `RENAME TABLE`,
`EXCHANGE TABLES` и `ON CLUSTER` из ClickHouse, `CLONE`, `LIKE`, CTE,
подзапросы, временные таблицы, `GO` и `UPDATE alias FROM` из T-SQL. Диалекты:
PostgreSQL, MySQL, SQL Server, Oracle, Snowflake, BigQuery, Redshift, ClickHouse,
Hive / Spark SQL, Teradata, Greenplum и другие с похожим синтаксисом.
Обрабатываются комментарии, строки и имена в кавычках (`"x"`, `` `x` ``, `[x]`).

Подробнее, с примерами кода — в разделе [Что распознаётся](docs/ru/recognition.md).

### Ограничения

dag2drawio не запускает код. Задачи, которые строятся из данных, известных только
во время работы (запрос к базе, ответ API, переменная окружения), не видны.
Динамический SQL, который склеивается во время работы, не разбирается.
Происхождение на уровне колонок не строится. Если чего-то не хватает,
[создайте issue](https://github.com/Siyavush3/dag2drawio/issues) с небольшим примером.

## Схема

* Страница «Потоки данных» (DAG два или больше): каждый DAG — один блок с описанием,
  расписанием и числом задач; таблицы собраны по схемам, справочники (только чтение) —
  в отдельном контейнере.
* Технические копии таблицы (`_tmp`, `_tmp_local`, `_local`, `_new`, `_old`, `_bak`...)
  показываются как сама таблица; их имена — в подсказке.
* Каждый DAG — контейнер. Группы задач — вложенные контейнеры.
* Цвет показывает вид задачи: сенсор, SQL, Python, Bash, контейнер, триггер, mapped.
* Таблицы раскрашены по роли: источник (только читается), промежуточная, итоговая (только пишется).
* Наведите мышь на фигуру, чтобы увидеть файл и строку, оператор и SQL.
* У каждой фигуры есть атрибуты `kind` и `defined_in`. Их видно в «Изменить данные»
  в draw.io, по ним работает поиск.
* Раскладка слоистая (Sugiyama) с уменьшением пересечений. После неё всё можно
  двигать — draw.io сохраняет связи.

Подробнее — в разделе [Как читать схему](docs/ru/diagram.md).

## Сборка из исходников

Нужны CMake 3.16+ и компилятор C++17 (MSVC 2019+, GCC 9+, Clang 9+, MinGW-w64 с GCC 9+).
Для приложения нужен Qt 6 (или Qt 5.15) с модулем Widgets. Без Qt собирается только
программа командной строки.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release      # при необходимости -DCMAKE_PREFIX_PATH=<папка Qt>
cmake --build build --config Release
ctest --test-dir build -C Release
cmake --install build --prefix ./dist      # в Windows и macOS копирует Qt рядом с приложением
```

Подробнее — в разделе [Для разработчиков](docs/ru/development.md).

## Участие

Самая полезная помощь — сообщение об ошибке с небольшим примером кода.
См. [CONTRIBUTING.md](CONTRIBUTING.md).

## Лицензия

[MIT](LICENSE)

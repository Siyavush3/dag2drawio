<p align="center"><img src="docs/logo.png" width="96" alt="dag2drawio logo"></p>

<h1 align="center">dag2drawio</h1>

<p align="center">
Turn SQL scripts and Python DAGs (Airflow, Prefect, Dagster, dbt) into editable <a href="https://www.drawio.com/">draw.io</a> diagrams.<br>
Offline. No API. No Python needed. A desktop app and a small command line tool.
</p>

<p align="center">
<a href="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml"><img src="https://github.com/Siyavush3/dag2drawio/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Siyavush3/dag2drawio/releases/latest"><img src="https://img.shields.io/github/v/release/Siyavush3/dag2drawio" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT"></a>
</p>

<p align="center"><b>English</b> · <a href="README.ru.md">Русский</a> · <a href="docs/ru/README.md">Документация на русском</a></p>

---

![dag2drawio app](docs/images/app-en-dag.png)

## What it does

You point dag2drawio at a folder with your pipeline code. It reads the files and
writes one `.drawio` file that you can open in draw.io / diagrams.net, VS Code
(Draw.io Integration extension), Confluence or Obsidian, and edit by hand.

* **Python DAGs.** It finds DAGs, tasks, task groups and the dependencies between
  them. It shows links between DAGs (sensors, triggers, datasets).
* **SQL.** It builds table-level lineage: which statement reads which tables and
  writes which tables.
* **Both together.** When a task runs SQL (`sql=...`, `query=...`, a `.sql` file
  from `template_searchpath`), the task is linked to the tables it reads and writes.
* **Inside the task code.** It follows the functions a task runs: SQL passed to
  `cursor.execute(...)` or any other call, a `.sql` file opened with `open()`,
  Kafka topics and S3.
* **Data flow overview.** With two or more DAGs the first page shows each DAG as
  one block between the tables, Kafka topics and S3 it reads and writes:
  `Kafka → DAG → S3 → DAG → tables → DAG → mart`.

You choose what to document:

| Mode | What is on the diagram | Command line |
|---|---|---|
| **DAGs and SQL** | DAG pages and a SQL lineage page; tasks linked to their tables | default, `--mode all` |
| **SQL only** | Table lineage from `.sql` files and from the SQL inside tasks. No DAGs. | `--sql-only` |
| **DAGs only** | Tasks, groups, dependencies, links between DAGs. No tables. | `--dag-only` |

Try the result: [open `docs/examples.drawio` in diagrams.net](https://app.diagrams.net/#Uhttps%3A%2F%2Fraw.githubusercontent.com%2FSiyavush3%2Fdag2drawio%2Fmain%2Fdocs%2Fexamples.drawio)
(this diagram was made from the [`examples`](examples) folder).

## Why it is safe and light

* **Nothing is executed.** Python code is parsed and interpreted symbolically.
  Your DAG files are never imported or run, so no Airflow or database is needed.
* **Nothing leaves your computer.** There are no network calls, no telemetry, no API keys.
* **Light.** The core is plain C++17 with no third-party libraries; the app uses Qt.
  A typical project needs about 30 MB of RAM, a project with 3,000 tasks about 140 MB.
  Any PC with 4 GB of RAM is enough.

## Install

Download a file from the [latest release](https://github.com/Siyavush3/dag2drawio/releases/latest):

| System | File | Notes |
|---|---|---|
| Windows 10/11 64-bit | `dag2drawio-<ver>-setup-x64.exe` | Installer: app and command line tool. Optional PATH entry and "Document with dag2drawio" in the folder context menu. No admin rights needed. |
| Windows 7/8/10 32-bit | `dag2drawio-<ver>-setup-x86.exe` | The same app built with Qt 5.15 for old systems. |
| Windows portable | `dag2drawio-<ver>-win64.zip` / `-win32.zip` | Unpack and run `bin\dag2drawio-gui.exe`. |
| Debian / Ubuntu 22.04+ | `dag2drawio_<ver>_amd64.deb` | `sudo apt install ./dag2drawio_<ver>_amd64.deb` |
| Linux, other | `dag2drawio-<ver>-Linux.tar.gz` | The app needs Qt 6 from your distribution. |
| Linux, command line only | `dag2drawio-linux-x64` | A single file. |
| macOS 12+ | `dag2drawio-<ver>-Darwin.tar.gz` | `dag2drawio.app` and the command line tool. Intel and Apple Silicon. |

The Windows builds include Qt and the runtime. You do not need to install anything else.

## Usage

### The app

1. Start **dag2drawio**. Drag folders or files onto the window, or press **Add folder...**.
2. Choose what to document: DAGs and SQL, SQL only or DAGs only.
3. Press **Create diagram** (F5). The diagram appears in the window and is saved to a `.drawio` file.
4. Click a shape to see its file and line, its links and its SQL. Search with Ctrl+F.
5. Press **Open in draw.io** to edit the diagram, or **Save PNG...** for a picture.

The interface is in English and Russian (**View → Language**).
You can also right-click a folder in Explorer and choose **Document with dag2drawio**.

### Command line

```
dag2drawio ./airflow/dags                  # writes dags.drawio
dag2drawio dags/ sql/ -o docs/pipelines.drawio
dag2drawio --sql-only --group-sql file -d TB warehouse/
dag2drawio --dag-only --split dags/        # only DAGs, one page per DAG
dag2drawio -f mermaid dags/ -o -           # Mermaid to stdout (for Markdown)
dag2drawio -f json dags/ -o graph.json     # the graph as JSON
```

| Option | Meaning |
|---|---|
| `-o, --output FILE` | Output file. `-` writes to stdout. Default: `<input-name>.drawio`. |
| `-f, --format` | `drawio` (default), `mermaid` or `json`. |
| `-m, --mode MODE` | `all` (default), `sql` or `dag`. |
| `--sql-only`, `--dag-only` | Short forms of `--mode sql` and `--mode dag`. |
| `--task-sql`, `--no-task-sql` | Use or ignore the SQL of tasks. On by default in `all` and `sql` modes; in `dag` mode `--task-sql` shows the tables next to the tasks. |
| `-d, --direction` | `LR` (left to right, default) or `TB` (top to bottom). |
| `--split` | One page per DAG. Default: all DAGs on one page. |
| `--no-flow` | No "Data flow" page (each DAG as one block between the data it reads and writes). |
| `--keep-temp-tables` | Show technical copies (`x_tmp`, `x_tmp_local`, `x_local` ...) as separate tables. By default they are shown as `x`. |
| `--group-sql MODE` | Group tables by `schema` (default), `file` or `none`. |
| `--all-python` | Parse every `.py` file. By default only files that mention airflow, prefect, dagster, `DAG(` or `@task` are parsed. |
| `-x, --exclude PATTERN` | Skip paths that contain the text or match the `*` `?` glob. Can be repeated. |
| `--no-queries` | Do not show `SELECT` statements that write nothing. |
| `--edge-labels` | Show statement types (INSERT, MERGE, ...) on SQL edges. |
| `--no-legend` | Do not add the legend. |
| `-q`, `-v`, `-h` | Quiet, version, help. |

Folders such as `.git`, `venv`, `node_modules`, `target` and `dbt_packages` are skipped.

### Keep diagrams up to date in CI

```yaml
- name: Document pipelines
  run: |
    curl -sLo dag2drawio https://github.com/Siyavush3/dag2drawio/releases/latest/download/dag2drawio-linux-x64
    chmod +x dag2drawio
    ./dag2drawio --dag-only --split dags/ -o docs/dags.drawio
    ./dag2drawio --sql-only sql/ dags/ -o docs/lineage.drawio
```

## What is recognized

**Airflow**
* `DAG(...)`, `with DAG(...)`, `@dag`; `schedule`, `schedule_interval`, `tags`, `description`, `template_searchpath`.
* Any operator call with `task_id=`, `@task`, `@task.bash`, `@task.virtualenv` and other `@task.*` forms.
* `>>`, `<<`, lists on both sides, `set_upstream`, `set_downstream`, `chain`, `chain_linear`, `cross_downstream`.
* `TaskGroup` (with and as decorator `@task_group`), nested groups.
* `.override(task_id=...)`, `.partial(...).expand(...)` (shown as mapped tasks).
* Loops over literal lists, `range`, `enumerate`, `zip`, `dict.items()`, dict keys; f-strings with any expression (`f"{dag.dag_id}_load"`), `str.format`, `%` formatting, slices, string methods; `__file__`, `os.path` and `pathlib`; helper functions that create tasks.
* The code a task runs (`@task` body, `python_callable=`, the functions they call): SQL passed to any call, `.sql` files read with `open()` / `Path.read_text()`, Kafka topics (`topic=`), S3 (`s3://`, `*_s3` calls), `<A>To<B>Operator` transfers. A DAG name like `KAFKA2S3_x` or `s3_to_ch_x` fills in what the code does not show.
* `ExternalTaskSensor`, `ExternalTaskMarker`, `TriggerDagRunOperator`: dashed links between DAGs.
* Datasets / Assets: `outlets=`, `inlets=`, `schedule=[Dataset(...)]`.
* SQL from `sql=`, `query=`, `bql=`, `.sql` files (relative to the DAG, `sql/` or `template_searchpath`).

**Prefect**: `@flow`, `@task`, calls, `.submit()`, `.map()`, `wait_for=`, data flow through variables.

**Dagster**: `@op`, `@job`, `@graph`, `@asset` (dependencies from parameters and `deps=`).

**dbt**: `ref()`, `source()`, `config(materialized=...)`, `this`, snapshots. Jinja blocks and macros are skipped.

**SQL**: `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `MERGE`, `CREATE TABLE/VIEW ... AS`,
`SELECT INTO`, `COPY`, `LOAD`, `INSERT ALL`, `ALTER ... RENAME`, `RENAME TABLE`,
ClickHouse `EXCHANGE TABLES` and `ON CLUSTER`, `CLONE`, `LIKE`, CTEs,
subqueries, temporary tables, T-SQL `GO` and `UPDATE alias FROM`. Dialects:
PostgreSQL, MySQL, SQL Server, Oracle, Snowflake, BigQuery, Redshift, ClickHouse,
Hive / Spark SQL, Teradata, Greenplum and others with similar syntax.
Comments, strings and quoted names (`"x"`, `` `x` ``, `[x]`) are handled.

### Limits

dag2drawio does not run your code. Tasks that are built from data known only at
run time (a database query, an API response, an environment variable) cannot be
seen. Dynamic SQL in strings that are assembled at run time is not parsed.
Column-level lineage is not supported. If something you need is missing, please
[open an issue](https://github.com/Siyavush3/dag2drawio/issues) with a small example.

## The diagram

* The "Data flow" page (two or more DAGs): each DAG is one block with its
  description, schedule and number of tasks; tables are grouped by schema,
  with read-only (reference) tables in their own box.
* Technical copies of a table (`_tmp`, `_tmp_local`, `_local`, `_new`, `_old`,
  `_bak` ...) are shown as the table itself; the names are in its tooltip.
* Each DAG is a container. Task groups are nested containers.
* Colors show the kind of task: sensor, SQL, Python, Bash, container, trigger, mapped.
* Tables are colored by role: source (only read), intermediate, final (only written).
* Hover over a shape to see its file and line, operator and SQL.
* Each shape has the attributes `kind` and `defined_in`. You can use them in
  draw.io "Edit Data" and for search.
* The layout is a layered (Sugiyama) layout with crossing reduction. You can
  move anything after that; draw.io keeps the connections.

## Build from source

You need CMake 3.16+ and a C++17 compiler (MSVC 2019+, GCC 9+, Clang 9+, MinGW-w64 with GCC 9+).
The app needs Qt 6 (or Qt 5.15) with the Widgets module. Without Qt only the
command line tool is built.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release      # add -DCMAKE_PREFIX_PATH=<Qt dir> if needed
cmake --build build --config Release
ctest --test-dir build -C Release
cmake --install build --prefix ./dist      # copies Qt next to the app on Windows and macOS
```

CMake options: `DAG2DRAWIO_BUILD_GUI`, `DAG2DRAWIO_BUILD_TESTS`, `DAG2DRAWIO_STATIC_RUNTIME`,
`DAG2DRAWIO_DEPLOY_QT`, `DAG2DRAWIO_WIN_RESOURCES`. All are `ON` by default.

The Windows installer is made with [Inno Setup 6](https://jrsoftware.org/isinfo.php):

```
iscc /DAppVersion=1.0.0 /DArch=x64 /DSourceDir=%CD%\dist packaging\windows\dag2drawio.iss
```

### Project layout

```
src/core/   parsers (sql.cpp, python.cpp), graph, layout, draw.io/Mermaid/JSON output
src/cli/    command line tool
src/gui/    desktop app (Qt Widgets)
tests/      unit tests (no test framework needed)
examples/   sample Airflow, Prefect, Dagster, dbt and SQL projects
packaging/  Windows installer script
docs/       documentation (Russian: docs/ru), example diagrams, screenshots
```

## Contributing

Bug reports with a small code sample are the most useful help. See
[CONTRIBUTING.md](CONTRIBUTING.md).

## License

[MIT](LICENSE)

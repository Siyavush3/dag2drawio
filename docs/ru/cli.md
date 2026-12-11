# Командная строка

[← Содержание](README.md)

Программа командной строки называется `dag2drawio` (`dag2drawio.exe` в Windows).
Она делает то же, что приложение, и подходит для скриптов и CI.

```
dag2drawio [параметры] <путь>...
```

`<путь>` — папка (просматривается со всеми вложенными папками) или файл `.sql` / `.py`.
Можно указать несколько путей.

## Параметры

### Результат

| Параметр | Что делает |
|---|---|
| `-o`, `--output ФАЙЛ` | Куда сохранить. `-` — вывести в консоль (stdout). По умолчанию `<имя-входа>.drawio` в текущей папке. |
| `-f`, `--format ФОРМАТ` | `drawio` (по умолчанию), `mermaid` (или `mmd`), `json`. |

### Что документировать

| Параметр | Что делает |
|---|---|
| `-m`, `--mode РЕЖИМ` | `all` — DAG и SQL (по умолчанию), `sql` — только SQL, `dag` — только DAG. См. [Режимы](modes.md). |
| `--sql-only` | То же, что `--mode sql`. |
| `--dag-only` | То же, что `--mode dag`. Старое имя `--python-only` тоже работает. |
| `--task-sql` | Использовать SQL задач (`sql=`, `query=`, файлы-шаблоны). В режиме `dag` — показать таблицы, которые читают и пишут задачи. |
| `--no-task-sql` | Не использовать SQL задач. |
| `--all-python` | Разбирать все файлы `.py`, а не только те, где есть `airflow`, `prefect`, `dagster`, `DAG(` или `@task`. |
| `-x`, `--exclude ШАБЛОН` | Пропустить пути, которые содержат текст или подходят под маску `*` `?`. Можно повторять. |
| `--no-queries` | Не показывать `SELECT`, которые ничего не записывают. |
| `--keep-temp-tables` | Показывать технические копии таблиц (`x_tmp`, `x_tmp_local`, `x_local`...) отдельно. По умолчанию они показываются как таблица `x`. См. [Что распознаётся](recognition.md#технические-копии-таблиц). |

### Схема

| Параметр | Что делает |
|---|---|
| `-d`, `--direction НАПР` | `LR` — слева направо (по умолчанию), `TB` — сверху вниз. |
| `--split` | Каждый DAG на отдельной странице. |
| `--no-flow` | Без страницы «Потоки данных» (каждый DAG одним блоком между данными, которые он читает и пишет). |
| `--group-sql РЕЖИМ` | Группировать таблицы: `schema` (по умолчанию), `file`, `none`. |
| `--edge-labels` | Подписать тип запроса (INSERT, MERGE...) на связях SQL. |
| `--no-legend` | Не добавлять легенду. |

### Прочее

| Параметр | Что делает |
|---|---|
| `-q`, `--quiet` | Выводить только ошибки. |
| `-v`, `--version` | Показать версию. |
| `-h`, `--help` | Показать справку. |

## Примеры

```
# Весь проект: DAG и SQL
dag2drawio ~/projects/etl

# Несколько папок в один файл
dag2drawio dags/ sql/ -o docs/pipelines.drawio

# Только происхождение данных, таблицы сгруппированы по файлам, сверху вниз
dag2drawio --sql-only --group-sql file -d TB warehouse/

# Только DAG, каждый на своей странице
dag2drawio --dag-only --split dags/

# Только DAG, но с таблицами задач
dag2drawio --dag-only --task-sql dags/

# Без тестов и архива
dag2drawio -x tests -x "archive/*" -x "*_old.sql" проект/

# Mermaid в консоль, например для вставки в README
dag2drawio -f mermaid --dag-only dags/ -o -

# Граф в JSON для своих проверок
dag2drawio -f json проект/ -o graph.json
```

В Windows пути с пробелами берите в кавычки: `dag2drawio "C:\Мои проекты\etl"`.
Русские буквы в путях и в коде поддерживаются.

## Что выводится

В поток ошибок (stderr) программа пишет ход работы:

```
files: 10
mode: all
SQL files: 5, Python files: 5 (with pipelines: 5)
DAGs: 5, tasks: 30, tables: 18, links: 56, pages: 2
Written: etl.drawio
```

Строки `warning:` сообщают о файлах, часть которых не удалось разобрать. Эти части пропущены,
остальное попало на схему.

## Коды возврата

| Код | Значение |
|---|---|
| 0 | Схема сохранена. |
| 1 | Ошибка работы: нет подходящих файлов, нечего рисовать, не удалось записать файл. |
| 2 | Ошибка в параметрах. |

## Схемы в CI

Схему можно пересобирать при каждом изменении кода и хранить рядом с ним.

### GitHub Actions

```yaml
name: Diagrams
on:
  push:
    branches: [main]
    paths: ["dags/**", "sql/**"]
permissions:
  contents: write
jobs:
  diagrams:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Build diagrams
        run: |
          curl -sLo dag2drawio https://github.com/Siyavush3/dag2drawio/releases/latest/download/dag2drawio-linux-x64
          chmod +x dag2drawio
          ./dag2drawio --dag-only --split dags/ -o docs/dags.drawio
          ./dag2drawio --sql-only sql/ dags/ -o docs/lineage.drawio
      - name: Commit
        run: |
          git config user.name "github-actions"
          git config user.email "github-actions@users.noreply.github.com"
          git add docs/*.drawio
          git diff --cached --quiet || git commit -m "Update diagrams" && git push
```

### GitLab CI

```yaml
diagrams:
  image: ubuntu:24.04
  script:
    - apt-get update && apt-get install -y curl
    - curl -sLo dag2drawio https://github.com/Siyavush3/dag2drawio/releases/latest/download/dag2drawio-linux-x64
    - chmod +x dag2drawio
    - ./dag2drawio dags/ sql/ -o pipelines.drawio
  artifacts:
    paths: [pipelines.drawio]
```

### Проверка перед коммитом (pre-commit)

```yaml
# .pre-commit-config.yaml
repos:
  - repo: local
    hooks:
      - id: dag2drawio
        name: Update DAG diagram
        entry: dag2drawio dags/ -q -o docs/dags.drawio
        language: system
        pass_filenames: false
        files: ^dags/
```

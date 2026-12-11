# Что распознаётся

[← Содержание](README.md)

dag2drawio не запускает код. Python разбирается и «проигрывается» внутри программы:
она следит за переменными, циклами и вызовами функций, но не выполняет ничего настоящего.
Поэтому не нужны ни Airflow, ни база данных, ни доступ к серверам.

## Airflow

### DAG

Все способы объявить DAG:

```python
with DAG("sales_etl", schedule="0 3 * * *", tags=["sales"]) as dag:
    ...

dag = DAG(dag_id="crm_export", schedule_interval="@daily")

@dag(schedule="@hourly")
def reporting():
    ...
reporting()
```

На схеме DAG — серый контейнер. Под именем — расписание. Описание (`description`, `doc_md`)
и теги видны в подсказке.

### Задачи

* Любой вызов с `task_id=`: `PythonOperator`, `BashOperator`, `SQLExecuteQueryOperator`,
  `KubernetesPodOperator`, свои операторы и т. д. Под именем задачи — имя оператора.
* Декораторы `@task`, `@task.bash`, `@task.virtualenv`, `@task.docker` и другие `@task.*`.
* `.override(task_id=...)` — новое имя задачи.
* `.partial(...).expand(...)` и `.expand(...)` — задача с динамическим размножением (mapped),
  на схеме с тенью и пометкой `[mapped]`.

Цвет задачи зависит от оператора: сенсоры, SQL, Python, Bash, контейнеры, ветвления,
запуск других DAG, уведомления. Подробнее — в разделе [Как читать схему](diagram.md).

### Зависимости

```python
a >> b >> [c, d]
[c, d] >> e
e << f
a.set_downstream(b)
b.set_upstream(a)
chain(a, [b, c], d)
chain_linear(a, [b, c], [d, e])
cross_downstream([a, b], [c, d])
```

В TaskFlow зависимости появляются и из передачи данных: если результат одной задачи передан в другую,
между ними будет стрелка.

```python
@task
def extract(): ...
@task
def load(rows): ...
load(extract())      # extract → load
```

### Группы задач

```python
with TaskGroup("staging") as staging:
    ...

@task_group
def delivery():
    ...
```

Группа — фиолетовый пунктирный контейнер внутри DAG. Вложенные группы тоже поддерживаются.
Стрелка «в группу» или «из группы» рисуется к контейнеру группы.

### Циклы и функции

Программа понимает, когда задачи создаются в цикле или функцией:

```python
for table in ["orders", "customers", "products"]:
    BashOperator(task_id=f"download_{table}", bash_command=f"load.sh {table}")

def make_export(name):
    return PythonOperator(task_id=f"export_{name}", python_callable=export)

for name in ("contacts", "deals"):
    begin >> make_export(name) >> done
```

Поддерживаются `range`, `enumerate`, `zip`, `dict.items()`, списки, кортежи, словари, f-строки,
`str.format`, форматирование через `%` (`"load_%s" % name`), сложение строк, константы на уровне модуля.

### Связи между DAG

* `ExternalTaskSensor(external_dag_id=..., external_task_id=...)` — красная пунктирная стрелка
  «waits for» от задачи другого DAG к сенсору.
* `TriggerDagRunOperator(trigger_dag_id=...)` — стрелка «triggers» к запускаемому DAG.
* Если нужный DAG не попал в выбранные папки, он рисуется красным шестиугольником «DAG ...».

### Datasets и Assets

```python
orders = Dataset("s3://lake/orders")
produce = PythonOperator(task_id="produce", outlets=[orders], ...)

with DAG("consumer", schedule=[orders]):
    ...
```

Датасет — жёлтый параллелограмм. От задачи-производителя к датасету и от датасета к DAG-потребителю
идут жёлтые пунктирные стрелки. `Asset` (Airflow 3) работает так же.

### SQL в задачах

Программа берёт SQL из параметров `sql`, `query`, `hql`, `sql_query`, `statement`, `statements`,
`select_statement`, `sql_file`, `bql`, `sqls`, `configuration`. Если значение — имя файла `.sql`, файл ищется:

1. среди найденных файлов SQL (по пути или по имени);
2. рядом с файлом DAG;
3. в папке `sql/` рядом с DAG;
4. в папках `template_searchpath` из параметров DAG.

Если файл не найден, на схеме появится фигура «документ» с пометкой «file not found».

## Prefect

```python
@flow
def etl():
    rows = extract()
    clean = transform.submit(rows)
    load(clean, wait_for=[clean])
```

`@flow` — контейнер, `@task` — задачи. Зависимости — из передачи данных, `.submit()`, `.map()`
и `wait_for=`.

## Dagster

```python
@op
def fetch(): ...

@job
def daily():
    store(clean(fetch()))

@asset
def orders(raw_orders): ...           # raw_orders → orders

@asset(deps=[orders])
def report(): ...                     # orders → report
```

`@job` и `@graph` — контейнеры, `@op` — задачи. Для `@asset` зависимости берутся из параметров
функции и из `deps=`. Ассеты одного файла собираются в контейнер с именем файла.

## dbt

* `{{ ref('stg_orders') }}` и `{{ source('shop', 'orders') }}` — таблицы-источники.
* Сама модель — таблица с именем файла (`models/marts/customer_orders.sql` → `customer_orders`).
* `{{ config(materialized='view') }}` — модель рисуется как представление,
  `ephemeral` — как серая пунктирная таблица.
* `{{ this }}`, `snapshot`, блоки `{% ... %}` и макросы обрабатываются или пропускаются,
  чтобы не мешать разбору SQL.

## SQL

### Запросы

| Запрос | Что получится |
|---|---|
| `INSERT INTO t SELECT ... FROM a JOIN b` | `a → t`, `b → t` |
| `CREATE TABLE t AS SELECT ...`, `CREATE VIEW v AS ...` | таблица или представление и их источники |
| `UPDATE t SET ... FROM a` (в т. ч. `UPDATE alias FROM` из T-SQL) | `a → t` |
| `DELETE FROM t USING a` / `WHERE ... IN (SELECT ... FROM a)` | `a → t` |
| `MERGE INTO t USING a` | `a → t` |
| `SELECT ... INTO t FROM a` | `a → t` |
| `INSERT ALL INTO t1 INTO t2 SELECT ...` (Oracle) | обе таблицы |
| `COPY INTO t FROM @stage`, `COPY t FROM 's3://...'`, `LOAD DATA` | файл или stage → `t` |
| `COPY INTO @stage FROM t` | `t` → stage |
| `ALTER TABLE a RENAME TO b` | `a → b` |
| `CREATE TABLE t LIKE a`, `CLONE a` | `a → t` |
| `SELECT ... FROM a` без записи | фигура «запрос SELECT» (можно отключить) |

Разбор понимает CTE (`WITH ... AS`), подзапросы, `UNION`, оконные функции, временные таблицы
(`#tmp`, `TEMP`, `TEMPORARY`), функции, внутри которых встречается `FROM`
(`EXTRACT(... FROM ...)`, `SUBSTRING(... FROM ...)`, `TRIM`), а также `IS DISTINCT FROM`.

### Диалекты

PostgreSQL, Greenplum, MySQL, MariaDB, SQL Server (T-SQL, разделитель `GO`), Oracle, Snowflake,
BigQuery, Redshift, ClickHouse, Hive, Spark SQL, Databricks, Teradata, Vertica, Trino, Presto
и другие с похожим синтаксисом. Обрабатываются комментарии `--`, `#`, `/* */`, строки,
имена в кавычках `"x"`, `` `x` ``, `[x]`.

### Таблицы на схеме

Таблицы раскрашиваются по роли на странице:

* **источник** (зелёная) — только читается;
* **итоговая** (оранжевая) — только записывается;
* **промежуточная** (синяя) — и читается, и записывается;
* **временная** (серая пунктирная).

## Ограничения

* Задачи, которые строятся из данных, известных только при запуске (запрос к базе, ответ API,
  переменные окружения, `Variable.get`), не видны. Цикл по такому списку пропускается.
* Динамический SQL, который склеивается из частей во время работы или собирается в процедуре,
  не разбирается.
* Происхождение на уровне колонок не строится — только на уровне таблиц.
* Если файл с DAG содержит синтаксическую ошибку, программа пропускает только испорченную
  инструкцию и пишет предупреждение в журнал.

Если чего-то не хватает, [создайте issue](https://github.com/Siyavush3/dag2drawio/issues/new/choose)
с небольшим примером кода. Уберите из примера пароли и внутренние имена.

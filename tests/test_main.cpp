// SPDX-License-Identifier: MIT
// Unit tests without a framework: run the binary, a non-zero exit code means failure.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "app.hpp"
#include "layout.hpp"
#include "python.hpp"
#include "render.hpp"
#include "sql.hpp"
#include "util.hpp"

using namespace d2d;

namespace {

int gFailures = 0;
int gChecks = 0;
std::string gTest;

#define CHECK(cond)                                                                                   \
    do {                                                                                              \
        ++gChecks;                                                                                    \
        if (!(cond)) {                                                                                \
            ++gFailures;                                                                              \
            std::cerr << "FAIL [" << gTest << "] " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                                             \
    } while (0)

#define CHECK_EQ(a, b)                                                                                     \
    do {                                                                                                   \
        ++gChecks;                                                                                         \
        auto va_ = (a);                                                                                    \
        auto vb_ = (b);                                                                                    \
        if (!(va_ == vb_)) {                                                                               \
            ++gFailures;                                                                                   \
            std::cerr << "FAIL [" << gTest << "] " << __FILE__ << ":" << __LINE__ << ": " #a " == " #b     \
                      << "\n    got: " << va_ << "\n    expected: " << vb_ << "\n";                        \
        }                                                                                                  \
    } while (0)

std::string joined(const std::vector<std::string>& v) {
    std::vector<std::string> s = v;
    std::sort(s.begin(), s.end());
    return join(s, ",");
}

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

struct Register {
    Register(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); }
};

#define TEST(name)                                \
    void name();                                  \
    Register reg_##name(#name, name);             \
    void name()

// ---------------------------------------------------------------------------
// SQL
// ---------------------------------------------------------------------------
TEST(sql_insert_select_join) {
    auto a = analyzeSql("INSERT INTO dwh.fact_sales (a, b)\nSELECT s.a, c.b FROM stg.sales s JOIN stg.customers c ON c.id = s.cid;");
    CHECK_EQ(a.statements.size(), size_t(1));
    auto& st = a.statements[0];
    CHECK_EQ(st.kind, std::string("INSERT"));
    CHECK_EQ(joined(st.targets), std::string("dwh.fact_sales"));
    CHECK_EQ(joined(st.sources), std::string("stg.customers,stg.sales"));
}

TEST(sql_ctas_with_cte_excludes_cte_names) {
    auto a = analyzeSql(
        "CREATE TABLE mart.x AS WITH base AS (SELECT * FROM raw.a), b2 AS (SELECT * FROM base JOIN raw.b USING (id))\n"
        "SELECT * FROM b2 LEFT JOIN raw.c ON TRUE");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(a.statements[0].kind, std::string("CTAS"));
    CHECK_EQ(joined(a.statements[0].targets), std::string("mart.x"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("raw.a,raw.b,raw.c"));
}

TEST(sql_with_insert_postgres) {
    auto a = analyzeSql("WITH src AS (SELECT * FROM raw.events) INSERT INTO core.events SELECT * FROM src;");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(joined(a.statements[0].targets), std::string("core.events"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("raw.events"));
}

TEST(sql_merge_using) {
    auto a = analyzeSql(
        "MERGE INTO core.users t USING (SELECT * FROM stg.users WHERE x = 1) s ON t.id = s.id\n"
        "WHEN MATCHED THEN UPDATE SET name = s.name\n"
        "WHEN NOT MATCHED THEN INSERT (id, name) VALUES (s.id, s.name);");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(a.statements[0].kind, std::string("MERGE"));
    CHECK_EQ(joined(a.statements[0].targets), std::string("core.users"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("stg.users"));
}

TEST(sql_function_from_is_not_a_table) {
    auto a = analyzeSql(
        "INSERT INTO t SELECT EXTRACT(YEAR FROM d), SUBSTRING(s FROM 2 FOR 3), TRIM(BOTH ' ' FROM x) FROM src.a "
        "WHERE a IS DISTINCT FROM b");
    CHECK_EQ(joined(a.statements[0].sources), std::string("src.a"));
}

TEST(sql_subquery_in_where_and_exists) {
    auto a = analyzeSql(
        "INSERT INTO t SELECT * FROM a WHERE id IN (SELECT id FROM b) AND EXISTS (SELECT 1 FROM c WHERE c.x = a.x)");
    CHECK_EQ(joined(a.statements[0].sources), std::string("a,b,c"));
}

TEST(sql_comma_join_and_aliases) {
    auto a = analyzeSql("CREATE VIEW v AS SELECT * FROM s1.a AS x, s1.b y, s2.c WHERE x.id = y.id");
    CHECK_EQ(a.statements[0].kind, std::string("VIEW"));
    CHECK(a.statements[0].targetIsView);
    CHECK_EQ(joined(a.statements[0].sources), std::string("s1.a,s1.b,s2.c"));
}

TEST(sql_quoted_identifiers) {
    auto a = analyzeSql("INSERT INTO \"Sales\".\"Fact\" SELECT * FROM `db`.`tbl` JOIN [dbo].[Customers] c ON 1=1");
    CHECK_EQ(joined(a.statements[0].targets), std::string("Sales.Fact"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("db.tbl,dbo.Customers"));
}

TEST(sql_comments_and_strings_ignored) {
    auto a = analyzeSql(
        "-- FROM fake1\n/* FROM fake2 */\nINSERT INTO t SELECT 'FROM fake3' AS s FROM real_table # comment FROM fake4\n");
    CHECK_EQ(joined(a.statements[0].sources), std::string("real_table"));
}

TEST(sql_update_from_and_delete_using) {
    auto a = analyzeSql(
        "UPDATE core.u SET x = s.x FROM stg.s WHERE u.id = s.id;\n"
        "DELETE FROM core.u USING stg.deleted d WHERE u.id = d.id;\n"
        "DELETE FROM core.u WHERE id IN (SELECT id FROM stg.gone);");
    CHECK_EQ(a.statements.size(), size_t(3));
    CHECK_EQ(a.statements[0].kind, std::string("UPDATE"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("stg.s"));
    CHECK_EQ(joined(a.statements[1].sources), std::string("stg.deleted"));
    CHECK_EQ(joined(a.statements[2].targets), std::string("core.u"));
    CHECK_EQ(joined(a.statements[2].sources), std::string("stg.gone"));
}

TEST(sql_tsql_update_alias_and_temp_tables) {
    auto a = analyzeSql(
        "SELECT * INTO #tmp FROM dbo.Orders\nGO\n"
        "UPDATE o SET o.x = 1 FROM dbo.Orders o JOIN #tmp t ON t.id = o.id\nGO\n");
    CHECK_EQ(a.statements.size(), size_t(2));
    CHECK_EQ(a.statements[0].kind, std::string("SELECT INTO"));
    CHECK_EQ(joined(a.statements[0].targets), std::string("#tmp"));
    CHECK(a.statements[0].targetIsTemp);
    CHECK_EQ(joined(a.statements[1].targets), std::string("dbo.orders"));
    CHECK_EQ(joined(a.statements[1].sources), std::string("#tmp"));
}

TEST(sql_statements_without_semicolons) {
    auto a = analyzeSql(
        "INSERT INTO a SELECT * FROM b\n"
        "INSERT INTO c SELECT * FROM a\n"
        "CREATE TABLE d AS SELECT * FROM c\n");
    CHECK_EQ(a.statements.size(), size_t(3));
    CHECK_EQ(joined(a.statements[2].targets), std::string("d"));
    CHECK_EQ(joined(a.statements[2].sources), std::string("c"));
}

TEST(sql_copy_and_stages) {
    auto a = analyzeSql(
        "COPY INTO raw.events FROM @stage/path/ FILE_FORMAT = (TYPE = JSON);\n"
        "COPY raw.users FROM 's3://bucket/users.csv';\n"
        "COPY (SELECT * FROM core.x) TO '/tmp/x.csv';");
    CHECK(a.statements.size() >= 2);
    CHECK_EQ(joined(a.statements[0].targets), std::string("raw.events"));
    CHECK_EQ(joined(a.statements[0].externalSources), std::string("@stage/path/"));
    CHECK_EQ(joined(a.statements[1].externalSources), std::string("s3://bucket/users.csv"));
}

TEST(sql_create_table_definition_and_like) {
    auto a = analyzeSql("CREATE TABLE IF NOT EXISTS s.t (id INT, name TEXT); CREATE TABLE s.t2 LIKE s.t;");
    CHECK_EQ(a.statements.size(), size_t(2));
    CHECK(a.statements[0].definitionOnly);
    CHECK_EQ(joined(a.statements[1].sources), std::string("s.t"));
}

TEST(sql_insert_overwrite_spark) {
    auto a = analyzeSql("INSERT OVERWRITE TABLE dw.daily PARTITION (dt='2024') SELECT * FROM ods.events LATERAL VIEW explode(x) t AS y");
    CHECK_EQ(joined(a.statements[0].targets), std::string("dw.daily"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("ods.events"));
}

TEST(sql_select_query) {
    auto a = analyzeSql("SELECT a FROM x.y ORDER BY a;");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK(a.statements[0].isQuery);
    CHECK_EQ(joined(a.statements[0].sources), std::string("x.y"));
}

TEST(sql_union_and_parenthesized_select) {
    auto a = analyzeSql("INSERT INTO t (SELECT * FROM a UNION ALL SELECT * FROM b) ");
    CHECK_EQ(joined(a.statements[0].sources), std::string("a,b"));
}

TEST(sql_dollar_quoted_function_body_skipped) {
    auto a = analyzeSql("CREATE FUNCTION f() RETURNS void AS $$ INSERT INTO x SELECT * FROM y $$ LANGUAGE sql;\n"
                        "INSERT INTO z SELECT * FROM w;");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(joined(a.statements[0].targets), std::string("z"));
}

TEST(sql_dbt_model) {
    auto a = analyzeSql(
        "{{ config(materialized='table') }}\n"
        "with o as (select * from {{ ref('stg_orders') }}), c as (select * from {{ ref('jaffle', 'stg_customers') }})\n"
        "select * from o join c using (id) join {{ source('shop', 'payments') }} p on p.id = o.id\n"
        "{% if is_incremental() %} where x > (select max(x) from {{ this }}) {% endif %}",
        "orders");
    CHECK(a.dbtModel);
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(a.statements[0].kind, std::string("dbt model"));
    CHECK_EQ(joined(a.statements[0].targets), std::string("orders"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("shop.payments,stg_customers,stg_orders"));
}

TEST(sql_dbt_snapshot_and_view) {
    auto a = analyzeSql("{% snapshot orders_snapshot %}\nselect * from {{ source('shop','orders') }}\n{% endsnapshot %}", "x");
    CHECK_EQ(joined(a.statements[0].targets), std::string("orders_snapshot"));
    auto v = analyzeSql("{{ config(materialized='view') }} select * from {{ ref('a') }}", "b");
    CHECK(v.statements[0].targetIsView);
}

TEST(sql_jinja_placeholders_in_names) {
    auto a = analyzeSql("INSERT INTO {{ params.schema }}.orders SELECT * FROM {{ var('src') }}_raw.orders");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(joined(a.statements[0].targets), std::string("{{params.schema}}.orders"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("{{var('src')}}_raw.orders"));
}

TEST(sql_oracle_insert_all) {
    auto a = analyzeSql("INSERT ALL INTO a VALUES (1) INTO b VALUES (2) SELECT * FROM src");
    CHECK_EQ(joined(a.statements[0].targets), std::string("a,b"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("src"));
}

TEST(sql_alter_rename) {
    auto a = analyzeSql("ALTER TABLE s.new_t RENAME TO t");
    CHECK_EQ(a.statements.size(), size_t(1));
    CHECK_EQ(a.statements[0].kind, std::string("RENAME"));
}

TEST(sql_garbage_does_not_crash) {
    const char* inputs[] = {"", ";;;", "SELECT", "INSERT INTO", "((((", "))))", "FROM", "WITH x AS (",
                            "CREATE TABLE", "MERGE INTO t USING", "'unterminated", "\"q", "/* open", "{{ ref(",
                            "{% if", "$$ open", "[bracket", "COPY INTO", "DELETE", "UPDATE SET"};
    for (auto* in : inputs) {
        auto a = analyzeSql(in);
        (void)a;
    }
    CHECK(true);
}

// ---------------------------------------------------------------------------
// Python / Airflow
// ---------------------------------------------------------------------------
const PyTask* findTask(const PyAnalysis& a, const std::string& id) {
    for (auto& d : a.dags) {
        for (auto& t : d.tasks) {
            if (t.id == id) return &t;
        }
    }
    return nullptr;
}

std::string depsOf(const PyAnalysis& a) {
    std::vector<std::string> v;
    for (auto& d : a.deps) v.push_back(d.from.id + ">" + d.to.id);
    return joined(v);
}

TEST(py_classic_operators_and_bitshift) {
    auto a = analyzePython(R"(
from airflow import DAG
from airflow.operators.bash import BashOperator
with DAG("etl", schedule="@daily") as dag:
    a = BashOperator(task_id="a", bash_command="echo")
    b = BashOperator(task_id="b", bash_command="echo")
    c = BashOperator(task_id='c', bash_command="echo")
    d = BashOperator(task_id="d", bash_command="echo")
    a >> [b, c] >> d
    d << BashOperator(task_id="e")
)", "etl");
    CHECK_EQ(a.dags.size(), size_t(1));
    CHECK_EQ(a.dags[0].id, std::string("etl"));
    CHECK_EQ(a.dags[0].schedule, std::string("@daily"));
    CHECK_EQ(a.dags[0].tasks.size(), size_t(5));
    CHECK_EQ(depsOf(a), std::string("a>b,a>c,b>d,c>d,e>d"));
}

TEST(py_set_upstream_chain_cross_downstream) {
    auto a = analyzePython(R"(
from airflow.models.baseoperator import chain, cross_downstream
dag = DAG(dag_id="x")
t1 = EmptyOperator(task_id="t1", dag=dag)
t2 = EmptyOperator(task_id="t2", dag=dag)
t3 = EmptyOperator(task_id="t3", dag=dag)
t4 = EmptyOperator(task_id="t4", dag=dag)
t5 = EmptyOperator(task_id="t5", dag=dag)
t6 = EmptyOperator(task_id="t6", dag=dag)
t2.set_upstream(t1)
chain(t2, [t3, t4], [t5, t6])
cross_downstream([t1], [t6])
)", "x");
    CHECK_EQ(depsOf(a), std::string("t1>t2,t1>t6,t2>t3,t2>t4,t3>t5,t4>t6"));
    CHECK_EQ(findTask(a, "t1")->variant, std::string("empty"));
}

TEST(py_task_group_prefix_and_group_deps) {
    auto a = analyzePython(R"(
with DAG("g") as dag:
    start = EmptyOperator(task_id="start")
    with TaskGroup("load") as load:
        x = BashOperator(task_id="x")
        with TaskGroup(group_id="inner") as inner:
            y = BashOperator(task_id="y")
        x >> inner
    start >> load
)", "g");
    CHECK(findTask(a, "load.x") != nullptr);
    CHECK(findTask(a, "load.inner.y") != nullptr);
    CHECK_EQ(findTask(a, "load.inner.y")->group, std::string("load.inner"));
    CHECK_EQ(a.dags[0].groups.size(), size_t(2));
    CHECK_EQ(depsOf(a), std::string("load.x>load.inner,start>load"));
}

TEST(py_loop_generated_tasks) {
    auto a = analyzePython(R"(
with DAG("loop") as dag:
    end = EmptyOperator(task_id="end")
    for name in ["a", "b", "c"]:
        t = PythonOperator(task_id=f"load_{name}", python_callable=f)
        t >> end
    for i in range(2):
        EmptyOperator(task_id="n_{}".format(i))
)", "loop");
    CHECK(findTask(a, "load_a") && findTask(a, "load_b") && findTask(a, "load_c"));
    CHECK_EQ(depsOf(a), std::string("load_a>end,load_b>end,load_c>end"));
}

TEST(py_percent_format) {
    auto a = analyzePython(R"(
with DAG("pct") as dag:
    for i, name in enumerate(["a", "b"]):
        EmptyOperator(task_id="load_%s" % name)
        EmptyOperator(task_id="step_%02d_%s" % (i, name))
    EmptyOperator(task_id="%(x)s_done" % {"x": "all"})
    EmptyOperator(task_id="100%% %s" % unknown_value)
)", "pct");
    CHECK(findTask(a, "load_a") && findTask(a, "load_b"));
    CHECK(findTask(a, "step_00_a") && findTask(a, "step_01_b"));
    CHECK(findTask(a, "all_done"));
    CHECK(findTask(a, "100%% %s"));
}

TEST(py_taskflow_and_mapping) {
    auto a = analyzePython(R"(
from airflow.decorators import dag, task
@dag(schedule=None, tags=["x"])
def pipeline():
    @task
    def extract():
        return [1, 2]
    @task(task_id="tx")
    def transform(v):
        return v
    @task.bash
    def load(v):
        return "echo"
    data = extract()
    mapped = transform.expand(v=data)
    load(mapped)
    load.override(task_id="load_again")(data)
pipeline()
)", "pipe");
    CHECK_EQ(a.dags.size(), size_t(1));
    CHECK_EQ(a.dags[0].id, std::string("pipeline"));
    CHECK(findTask(a, "tx") && findTask(a, "tx")->mapped);
    CHECK_EQ(findTask(a, "load")->op, std::string("@task.bash"));
    CHECK_EQ(depsOf(a), std::string("extract>load_again,extract>tx,tx>load"));
}

TEST(py_task_group_decorator) {
    auto a = analyzePython(R"(
@dag()
def d():
    @task
    def a(): pass
    @task
    def b(x): pass
    @task_group
    def grp(v):
        b(v)
    first = a()
    grp(first) >> a()
d()
)", "d");
    CHECK(findTask(a, "grp.b") != nullptr);
    CHECK_EQ(depsOf(a), std::string("a>grp.b,grp>a__1"));
}

TEST(py_sql_and_cross_dag_links) {
    auto a = analyzePython(R"(
with DAG("s") as dag:
    w = ExternalTaskSensor(task_id="w", external_dag_id="up", external_task_id="done")
    q = SQLExecuteQueryOperator(task_id="q", sql="INSERT INTO a SELECT * FROM b")
    f = PostgresOperator(task_id="f", sql="queries/load.sql")
    t = TriggerDagRunOperator(task_id="t", trigger_dag_id="down")
    j = BigQueryInsertJobOperator(task_id="j", configuration={"query": {"query": "SELECT 1 FROM ds.t", "useLegacySql": False}})
)", "s");
    CHECK_EQ(findTask(a, "w")->externalDag, std::string("up"));
    CHECK_EQ(findTask(a, "w")->externalTask, std::string("done"));
    CHECK_EQ(findTask(a, "w")->variant, std::string("sensor"));
    CHECK_EQ(findTask(a, "q")->sqlTexts.size(), size_t(1));
    CHECK_EQ(joined(findTask(a, "f")->sqlFiles), std::string("queries/load.sql"));
    CHECK_EQ(findTask(a, "t")->triggerDag, std::string("down"));
    CHECK(findTask(a, "j")->sqlTexts.size() >= 1);
}

TEST(py_datasets) {
    auto a = analyzePython(R"(
DS = Dataset("s3://b/x")
with DAG("p", schedule=[DS]) as dag:
    EmptyOperator(task_id="t", outlets=[Dataset("s3://b/y")])
)", "p");
    CHECK_EQ(joined(a.dags[0].scheduleDatasets), std::string("s3://b/x"));
    CHECK_EQ(joined(findTask(a, "t")->outlets), std::string("s3://b/y"));
}

TEST(py_factory_function_and_orphan_tasks) {
    auto a = analyzePython(R"(
def make(name):
    return BashOperator(task_id="run_" + name, bash_command="x")
dag = DAG("f")
a = make("a")
b = make("b")
a >> b
)", "f");
    CHECK_EQ(a.dags.size(), size_t(1));
    CHECK_EQ(a.dags[0].tasks.size(), size_t(2));
    CHECK_EQ(depsOf(a), std::string("run_a>run_b"));
}

TEST(py_prefect_and_dagster) {
    auto p = analyzePython(R"(
from prefect import flow, task
@task
def e(): pass
@task
def l(x): pass
@flow(name="nightly")
def f():
    l(e())
)", "f");
    CHECK_EQ(p.dags.size(), size_t(1));
    CHECK_EQ(p.dags[0].id, std::string("nightly"));
    CHECK_EQ(depsOf(p), std::string("e>l"));

    auto d = analyzePython(R"(
from dagster import asset, op, job
@asset
def a(): pass
@asset
def b(a): pass
@op
def o1(): pass
@op
def o2(x): pass
@job
def j():
    o2(o1())
)", "defs");
    CHECK_EQ(d.dags.size(), size_t(2));
    CHECK_EQ(d.assetDeps.size(), size_t(1));
    CHECK_EQ(depsOf(d), std::string("o1>o2"));
}

TEST(py_syntax_errors_are_tolerated) {
    auto a = analyzePython(R"(
with DAG("ok") as dag:
    a = EmptyOperator(task_id="a")
    this is not ( valid python ]]
    b = EmptyOperator(task_id="b")
    a >> b
match command:
    case "x":
        c = 1
print(f"{a!r:>10}", lambda x: x + 1, [i for i in range(3) if i], {k: v for k, v in d.items()})
)", "ok");
    CHECK(a.parseErrors >= 1);
    CHECK_EQ(depsOf(a), std::string("a>b"));
}

TEST(py_garbage_does_not_crash) {
    const char* inputs[] = {"", "(", ")", "def", "def f(:", "@", "@task\n", "with", "for in", "class C(",
                            "\"\"\"open", "'x", "x = [", "a >> ", "lambda", "\tif x:\n  y\n\tz", "\\\n", "{**", "*"};
    for (auto* in : inputs) {
        auto a = analyzePython(in, "x");
        (void)a;
    }
    CHECK(true);
}

// ---------------------------------------------------------------------------
// Graph building, layout and rendering
// ---------------------------------------------------------------------------
std::vector<SourceFile> sampleFiles() {
    std::vector<SourceFile> files;
    SourceFile py;
    py.path = "dags/etl.py";
    py.text = R"(
from airflow import DAG
with DAG("etl") as dag:
    with TaskGroup("g") as g:
        a = SQLExecuteQueryOperator(task_id="a", sql="load.sql")
        b = SQLExecuteQueryOperator(task_id="b", sql="INSERT INTO mart.y SELECT * FROM stg.x")
    c = EmptyOperator(task_id="c")
    a >> b >> c
)";
    files.push_back(py);
    SourceFile sql;
    sql.path = "sql/load.sql";
    sql.isSql = true;
    sql.text = "INSERT INTO stg.x SELECT * FROM raw.x; CREATE VIEW mart.v AS SELECT * FROM mart.y;";
    files.push_back(sql);
    return files;
}

TEST(build_pages_and_links) {
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    CHECK_EQ(pages.size(), size_t(2));
    CHECK_EQ(stats.dags, 1);
    CHECK_EQ(stats.tasks, 3);
    const Graph& dagPage = pages[0];
    CHECK(dagPage.has("dag:etl"));
    CHECK(dagPage.has("dag:etl/g:g"));
    CHECK(dagPage.has("dag:etl/t:g.a"));
    CHECK(dagPage.has("tbl:stg.x"));
    bool write = false;
    for (auto& e : dagPage.edges()) {
        if (e.from == "dag:etl/t:g.a" && e.to == "tbl:stg.x" && e.kind == EdgeKind::TaskWrite) write = true;
    }
    CHECK(write);
    const Graph& lineage = pages[1];
    CHECK(lineage.has("tbl:mart.y"));
    CHECK(lineage.has("schema:mart"));
    CHECK_EQ(lineage.find("tbl:raw.x")->variant, std::string("source"));
    CHECK(lineage.find("tbl:mart.v")->kind == NodeKind::View);
}

bool overlaps(const Box& a, const Box& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

void checkNoOverlap(const Graph& g, bool lr) {
    LayoutOptions lo;
    lo.leftToRight = lr;
    auto boxes = layoutGraph(g, lo);
    const auto& nodes = g.nodes();
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Box& bi = boxes[nodes[i].id];
        CHECK(bi.w > 0 && bi.h > 0);
        for (size_t j = i + 1; j < nodes.size(); ++j) {
            if (nodes[i].parent != nodes[j].parent) continue;
            if (overlaps(bi, boxes[nodes[j].id])) {
                std::cerr << "  overlap: " << nodes[i].id << " / " << nodes[j].id << "\n";
                CHECK(false);
            }
        }
        // children inside their container
        if (!nodes[i].parent.empty()) {
            const Box& p = boxes[nodes[i].parent];
            CHECK(bi.x >= 0 && bi.y >= 0 && bi.x + bi.w <= p.w + 0.5 && bi.y + bi.h <= p.h + 0.5);
        }
    }
}

TEST(layout_has_no_overlaps) {
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    for (auto& p : pages) {
        checkNoOverlap(p, true);
        checkNoOverlap(p, false);
    }
    // A larger random-ish graph with a cycle and many isolated nodes.
    Graph g;
    for (int i = 0; i < 60; ++i) g.addNode("n" + std::to_string(i), NodeKind::Task, "node number " + std::to_string(i));
    for (int i = 0; i < 40; ++i) g.addEdge("n" + std::to_string(i), "n" + std::to_string((i * 7 + 3) % 40), EdgeKind::Dependency);
    g.addEdge("n5", "n0", EdgeKind::Dependency);
    checkNoOverlap(g, true);
    checkNoOverlap(g, false);
}

TEST(layout_flows_left_to_right) {
    Graph g;
    g.addNode("a", NodeKind::Task, "a");
    g.addNode("b", NodeKind::Task, "b");
    g.addNode("c", NodeKind::Task, "c");
    g.addEdge("a", "b", EdgeKind::Dependency);
    g.addEdge("b", "c", EdgeKind::Dependency);
    LayoutOptions lo;
    auto boxes = layoutGraph(g, lo);
    CHECK(boxes["a"].x < boxes["b"].x);
    CHECK(boxes["b"].x < boxes["c"].x);
}

TEST(render_drawio_is_well_formed) {
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    pages[0].nodes()[0].label = "<b>&\"quotes\"</b> \x01 Привет";
    std::string xml = renderOutput(pages, opt);
    CHECK(startsWith(xml, "<mxfile"));
    CHECK(xml.find("<diagram id=\"page-1\"") != std::string::npos);
    CHECK(xml.find("<diagram id=\"page-2\"") != std::string::npos);
    CHECK(xml.find('\x01') == std::string::npos);
    CHECK(xml.find("Привет") != std::string::npos);
    // Balanced tags (very small XML check).
    int depth = 0;
    for (size_t i = 0; i + 1 < xml.size(); ++i) {
        if (xml[i] != '<') continue;
        if (xml[i + 1] == '/') {
            --depth;
        } else if (xml[i + 1] != '?' && xml[i + 1] != '!') {
            size_t close = xml.find('>', i);
            if (close != std::string::npos && xml[close - 1] != '/') ++depth;
        }
        CHECK(depth >= 0);
    }
    CHECK_EQ(depth, 0);
    // Every edge refers to existing cells.
    std::set<std::string> ids;
    size_t pos = 0;
    while ((pos = xml.find(" id=\"", pos)) != std::string::npos) {
        size_t e = xml.find('"', pos + 5);
        ids.insert(xml.substr(pos + 5, e - pos - 5));
        pos = e;
    }
    pos = 0;
    while ((pos = xml.find(" source=\"", pos)) != std::string::npos) {
        size_t e = xml.find('"', pos + 9);
        CHECK(ids.count(xml.substr(pos + 9, e - pos - 9)) == 1);
        pos = e;
    }
}

TEST(render_mermaid_and_json) {
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    opt.format = "mermaid";
    std::string m = renderOutput(pages, opt);
    CHECK(m.find("flowchart LR") != std::string::npos);
    CHECK(m.find("subgraph") != std::string::npos);
    opt.format = "json";
    std::string j = renderOutput(pages, opt);
    CHECK(startsWith(j, "{"));
    CHECK(j.find("\"kind\": \"task_write\"") != std::string::npos);
}

TEST(split_mode_one_page_per_dag) {
    std::vector<SourceFile> files = sampleFiles();
    SourceFile second;
    second.path = "dags/other.py";
    second.text = "with DAG('other') as d:\n    EmptyOperator(task_id='x')\n";
    files.push_back(second);
    Options opt;
    opt.split = true;
    RunStats stats;
    auto pages = buildGraphs(files, opt, stats);
    // Data flow, etl, other, SQL lineage
    CHECK_EQ(pages.size(), size_t(4));
    CHECK_EQ(pages[0].name, std::string("Data flow"));
    opt.flow = false;
    RunStats s2;
    CHECK_EQ(buildGraphs(files, opt, s2).size(), size_t(3));
}

size_t countKind(const Graph& g, NodeKind k) {
    size_t n = 0;
    for (auto& node : g.nodes()) n += node.kind == k ? 1 : 0;
    return n;
}

TEST(mode_sql_only) {
    Options opt;
    opt.mode = Mode::Sql;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    CHECK_EQ(pages.size(), size_t(1));
    const Graph& g = pages[0];
    CHECK_EQ(g.name, std::string("SQL lineage"));
    CHECK_EQ(countKind(g, NodeKind::Task), size_t(0));
    CHECK_EQ(countKind(g, NodeKind::Dag), size_t(0));
    CHECK_EQ(stats.dags, 0);
    // Tables from the .sql file and from the SQL inside task "b".
    CHECK(g.has("tbl:raw.x"));
    CHECK(g.has("tbl:mart.y"));
    CHECK_EQ(stats.sqlTasks, 2);
    bool fromTask = false;
    for (auto& e : g.edges()) {
        if (e.from == "tbl:stg.x" && e.to == "tbl:mart.y" && e.label.find("etl.g.b") != std::string::npos) fromTask = true;
    }
    CHECK(fromTask);
    // Without the SQL of tasks only the .sql file remains: stg.x -> mart.y disappears.
    opt.taskSql = 0;
    RunStats s2;
    auto pages2 = buildGraphs(sampleFiles(), opt, s2);
    CHECK_EQ(pages2.size(), size_t(1));
    CHECK(pages2[0].has("tbl:raw.x"));
    bool link = false;
    for (auto& e : pages2[0].edges()) link = link || (e.from == "tbl:stg.x" && e.to == "tbl:mart.y");
    CHECK(!link);
    CHECK_EQ(s2.pyFiles, 0);
}

TEST(mode_dag_only) {
    Options opt;
    opt.mode = Mode::Dag;
    RunStats stats;
    auto pages = buildGraphs(sampleFiles(), opt, stats);
    CHECK_EQ(pages.size(), size_t(1));
    const Graph& g = pages[0];
    CHECK(g.has("dag:etl/t:g.a"));
    CHECK_EQ(countKind(g, NodeKind::Table), size_t(0));
    CHECK_EQ(stats.tables, 0);
    CHECK_EQ(stats.tasks, 3);
    // With --task-sql the tables of tasks are shown, still without a lineage page.
    opt.taskSql = 1;
    RunStats s2;
    auto pages2 = buildGraphs(sampleFiles(), opt, s2);
    CHECK_EQ(pages2.size(), size_t(1));
    CHECK(pages2[0].has("tbl:stg.x"));
    CHECK(pages2[0].has("tbl:mart.y"));
    CHECK(s2.tables >= 2);
}

TEST(mode_names) {
    Mode m = Mode::All;
    CHECK(parseMode("SQL", m) && m == Mode::Sql);
    CHECK(parseMode("dag", m) && m == Mode::Dag);
    CHECK(parseMode("python", m) && m == Mode::Dag);
    CHECK(parseMode("all", m) && m == Mode::All);
    CHECK(!parseMode("tables", m));
    CHECK_EQ(std::string(modeName(Mode::Sql)), std::string("sql"));
}

// ---------------------------------------------------------------------------
// Following the code of tasks
// ---------------------------------------------------------------------------
TEST(sql_clickhouse_exchange_rename) {
    auto a = analyzeSql(
        "EXCHANGE TABLES dw.sales_local AND dw.sales_tmp_local ON CLUSTER main;\n"
        "RENAME TABLE dw.a TO dw.b, dw.c TO dw.d;\n"
        "SYSTEM SYNC REPLICA dw.sales_local;");
    CHECK_EQ(a.statements.size(), size_t(2));
    CHECK_EQ(a.statements[0].kind, std::string("EXCHANGE"));
    CHECK_EQ(joined(a.statements[0].targets), std::string("dw.sales_local"));
    CHECK_EQ(joined(a.statements[0].sources), std::string("dw.sales_tmp_local"));
    CHECK_EQ(joined(a.statements[1].targets), std::string("dw.b,dw.d"));
}

TEST(sql_starts_like_sql) {
    CHECK(startsLikeSql("INSERT INTO t SELECT 1"));
    CHECK(startsLikeSql("  -- note\n  /* x */ (SELECT a FROM b)"));
    CHECK(startsLikeSql("with x as (select 1) select * from x"));
    CHECK(!startsLikeSql("Selected rows: 10"));
    CHECK(!startsLikeSql("Loading data into the table"));
    CHECK(!startsLikeSql("SELECT"));
}

TEST(py_strings_paths_and_fstrings) {
    PyOptions po;
    po.path = "/repo/dags/load_sales.py";
    auto a = analyzePython(R"PY(
import os
from os.path import basename, dirname, join
from pathlib import Path
NAME = basename(__file__)[:-3]
with DAG(dag_id=NAME) as dag:
    EmptyOperator(task_id=f"{dag.dag_id}_start")
    EmptyOperator(task_id=f"{NAME.upper()}_{len(NAME)}")
    EmptyOperator(task_id=Path(__file__).stem + "_stem")
    EmptyOperator(task_id=os.path.splitext(basename(__file__))[0] + "_ext")
    EmptyOperator(task_id="a,b,c".split(",")[-1] + "_last")
    EmptyOperator(task_id="_".join(["x", "y"]) + "{}".format("z"))
    EmptyOperator(task_id="  pad  ".strip() + "-" + "tmpl_$d".replace("$d", "2024"))
    EmptyOperator(task_id=NAME[-5:])
    for key in {"k1": 1, "k2": 2}:
        EmptyOperator(task_id=f"dict_{key}")
)PY", "x", po);
    CHECK_EQ(a.dags.size(), size_t(1));
    CHECK_EQ(a.dags[0].id, std::string("load_sales"));
    CHECK(findTask(a, "load_sales_start"));
    CHECK(findTask(a, "load_sales_stem"));
    CHECK(findTask(a, "load_sales_ext"));
    CHECK(findTask(a, "c_last"));
    CHECK(findTask(a, "x_yz"));
    CHECK(findTask(a, "pad-tmpl_2024"));
    CHECK(findTask(a, "sales"));
    CHECK(findTask(a, "dict_k1") && findTask(a, "dict_k2"));
    // A field that cannot be evaluated keeps its text.
    auto b = analyzePython("with DAG('d') as dag:\n    EmptyOperator(task_id=f'{cfg.prefix}_x')\n", "d");
    CHECK(findTask(b, "{cfg.prefix}_x"));
}

TEST(py_task_code_is_followed) {
    PyOptions po;
    po.path = "/repo/dags/sales.py";
    po.readFile = [](const std::string& path, std::string& text) {
        if (path != "/repo/dags/sql/sales.sql") return false;
        text = "SELECT s.id, c.name FROM raw.sales s JOIN raw.customers c ON s.cid = c.id WHERE s.dt >= '$start'";
        return true;
    };
    auto a = analyzePython(R"PY(
from os.path import basename, dirname, join
from airflow.decorators import task
TARGET = "dw.sales"
SQL_FILE = join(dirname(__file__), "sql", basename(__file__)[:-3] + ".sql")
TABLES = {"A": "dw.part_a", "B": "dw.part_b"}

def run_sql(conn, sql):
    conn.execute(sql)

def rebuild(**kwargs):
    with open(SQL_FILE) as f:
        select = f.read().replace("$start", kwargs["ds"])
    run_sql(None, f"CREATE TABLE {TARGET}_tmp AS {TARGET} ENGINE = Memory")
    run_sql(None, f"INSERT INTO {TARGET}_tmp\n{select}")
    log.info("SELECT finished")
    for name in TABLES:
        run_sql(None, f"INSERT INTO {TABLES[name]} SELECT * FROM {TARGET}_tmp")
    run_sql(None, f"EXCHANGE TABLES {TARGET} AND {TARGET}_tmp")

def helper_task():
    pass

with DAG(dag_id=basename(__file__)[:-3]) as dag:
    @task(task_id=f"{dag.dag_id}_load")
    def load(**kwargs):
        rebuild(**kwargs)
        helper()
    load()
    PythonOperator(task_id="classic", python_callable=rebuild)
)PY", "sales", po);
    const PyTask* t = findTask(a, "sales_load");
    CHECK(t != nullptr);
    if (!t) return;
    CHECK_EQ(a.dags[0].tasks.size(), size_t(2));  // following the code creates no tasks
    CHECK_EQ(t->usedFiles.size(), size_t(1));
    CHECK_EQ(t->usedFiles.empty() ? std::string() : t->usedFiles[0], std::string("/repo/dags/sql/sales.sql"));
    std::string all = join(t->codeSql, "\n");
    CHECK(all.find("INSERT INTO dw.sales_tmp\nSELECT s.id") != std::string::npos);
    CHECK(all.find("$start") != std::string::npos);  // unknown replacement keeps the placeholder
    CHECK(all.find("INSERT INTO dw.part_a SELECT") != std::string::npos);
    CHECK(all.find("INSERT INTO dw.part_b SELECT") != std::string::npos);
    CHECK(all.find("EXCHANGE TABLES dw.sales AND dw.sales_tmp") != std::string::npos);
    CHECK(all.find("SELECT finished") == std::string::npos);
    const PyTask* c = findTask(a, "classic");
    CHECK(c && c->codeSql.size() == t->codeSql.size());
}

TEST(py_kafka_s3_and_transfers) {
    auto a = analyzePython(R"PY(
from airflow.decorators import task
with DAG("io") as dag:
    @task
    def pull(**kwargs):
        read_messages_from_kafka(**kwargs)
        upload_to_s3(kwargs["data"], "s3://lake/raw/")
    pull(topic="clicks")
    @task
    def push():
        producer = KafkaProducer(bootstrap_servers="k:9092")
        producer.send("alerts", b"x")
        for batch in load_from_s3(bucket="lake"):
            pass
    push()
    GCSToS3Operator(task_id="copy", gcs_bucket="g", dest_s3_key="s3://lake/copy/")
    S3ToRedshiftOperator(task_id="to_dw", s3_bucket="lake", table="dw.events")
)PY", "io");
    const PyTask* pull = findTask(a, "pull");
    const PyTask* push = findTask(a, "push");
    const PyTask* copy = findTask(a, "copy");
    const PyTask* toDw = findTask(a, "to_dw");
    CHECK(pull && push && copy && toDw);
    if (!pull || !push || !copy || !toDw) return;
    CHECK_EQ(joined(pull->reads), std::string("kafka:clicks"));
    CHECK_EQ(joined(pull->writes), std::string("s3://lake/raw/"));
    CHECK_EQ(joined(push->writes), std::string("kafka:alerts"));
    CHECK_EQ(joined(push->reads), std::string("s3"));
    CHECK_EQ(joined(copy->reads), std::string("gcs"));
    CHECK_EQ(joined(copy->writes), std::string("s3"));
    CHECK_EQ(joined(toDw->reads), std::string("s3://lake"));
    CHECK(toDw->writes.empty());  // a SQL database: its tables come from the SQL
}

std::vector<SourceFile> flowFiles() {
    std::vector<SourceFile> files;
    SourceFile a;
    a.path = "dags/kafka2s3_events.py";
    a.text = R"PY(
from airflow.decorators import task
with DAG("kafka2s3_events", description="Events from Kafka to S3") as dag:
    @task
    def dump(**kwargs):
        export_topic_from_kafka(**kwargs)
    dump(topic="events")
)PY";
    files.push_back(a);
    SourceFile b;
    b.path = "dags/s3_to_ch_events.py";
    b.text = R"PY(
from airflow.decorators import task
def run(sql):
    client.execute(sql)
with DAG("s3_to_ch_events") as dag:
    @task
    def load():
        for t in ["raw.events", "raw.users"]:
            run(f"CREATE TABLE {t}_tmp_local AS {t}_local ENGINE = MergeTree ORDER BY id")
            run(f"CREATE TABLE {t}_tmp AS {t}_tmp_local ENGINE = Distributed(c, raw, x)")
            run(f"INSERT INTO {t}_tmp SELECT * FROM s3('https://lake/{t}.json')")
            run(f"EXCHANGE TABLES {t}_local AND {t}_tmp_local")
    load()
)PY";
    files.push_back(b);
    SourceFile c;
    c.path = "dags/build_mart.py";
    c.text = R"PY(
with DAG("build_mart") as dag:
    SQLExecuteQueryOperator(task_id="mart", sql="INSERT INTO mart.daily SELECT * FROM raw.events JOIN ref.days USING (d)")
)PY";
    files.push_back(c);
    return files;
}

TEST(build_data_flow_page) {
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(flowFiles(), opt, stats);
    CHECK(!pages.empty());
    if (pages.empty()) return;
    const Graph& f = pages[0];
    CHECK_EQ(f.name, std::string("Data flow"));
    CHECK(f.find("dag:kafka2s3_events") && f.find("dag:kafka2s3_events")->kind == NodeKind::Pipeline);
    CHECK(f.find("dag:kafka2s3_events") && f.find("dag:kafka2s3_events")->subtitle.find("Events from Kafka to S3") == 0);
    auto has = [&](const std::string& a, const std::string& b) {
        for (auto& e : f.edges()) {
            if (e.from == a && e.to == b) return true;
        }
        return false;
    };
    CHECK(has("io:kafka:events", "dag:kafka2s3_events"));
    CHECK(has("dag:kafka2s3_events", "io:s3"));             // from the DAG name
    CHECK(has("dag:s3_to_ch_events", "tbl:raw.events"));    // x_tmp, x_tmp_local, x_local -> x
    CHECK(has("dag:s3_to_ch_events", "tbl:raw.users"));
    CHECK(has("tbl:raw.events", "dag:build_mart"));
    CHECK(has("dag:build_mart", "tbl:mart.daily"));
    CHECK(!f.has("tbl:raw.events_tmp") && !f.has("tbl:raw.events_local"));
    CHECK(!has("tbl:raw.events", "dag:s3_to_ch_events"));  // no read of its own table
    CHECK(f.find("tbl:ref.days") && f.find("tbl:ref.days")->parent == "schema:ref");
    // The DAG pages and the lineage merge the copies too, unless asked not to.
    bool lineageTmp = false;
    for (auto& p : pages) {
        if (p.name == "SQL lineage") lineageTmp = p.has("tbl:raw.events_tmp");
    }
    CHECK(!lineageTmp);
    opt.mergeTechTables = false;
    RunStats s2;
    auto kept = buildGraphs(flowFiles(), opt, s2);
    CHECK(!kept.empty() && kept[0].has("tbl:raw.events_tmp") && kept[0].has("tbl:raw.events_tmp_local"));
    // Rendering the page works in every format.
    std::string xml = renderDrawio({f}, RenderOptions{});
    CHECK(xml.find("Kafka topic") != std::string::npos);
    CHECK(renderMermaid({f}, RenderOptions{}).find("[[") != std::string::npos);
}

TEST(build_reads_sql_file_opened_by_task) {
    std::vector<SourceFile> files;
    SourceFile py;
    py.path = "dags/report.py";
    py.absPath = "/w/dags/report.py";
    py.text = R"PY(
from os.path import join, dirname
with DAG("report") as dag:
    @task
    def build():
        sql = open(join(dirname(__file__), "sql", "report.sql")).read()
        hook.run(f"INSERT INTO mart.report {sql}")
    build()
)PY";
    files.push_back(py);
    SourceFile sql;
    sql.path = "dags/sql/report.sql";
    sql.absPath = "/w/dags/sql/report.sql";
    sql.isSql = true;
    sql.text = "SELECT * FROM raw.orders";
    files.push_back(sql);
    Options opt;
    RunStats stats;
    auto pages = buildGraphs(files, opt, stats);
    CHECK_EQ(pages.size(), size_t(2));
    if (pages.size() != 2) return;
    bool write = false;
    for (auto& e : pages[0].edges()) write = write || (e.to == "tbl:mart.report" && e.kind == EdgeKind::TaskWrite);
    CHECK(write);
    // The file is shown through the task, not as a separate SELECT.
    size_t queries = 0;
    bool link = false;
    for (auto& n : pages[1].nodes()) queries += n.kind == NodeKind::Query ? 1 : 0;
    for (auto& e : pages[1].edges()) link = link || (e.from == "tbl:raw.orders" && e.to == "tbl:mart.report");
    CHECK_EQ(queries, size_t(0));
    CHECK(link);
}

}  // namespace

int main() {
    for (auto& t : registry()) {
        gTest = t.name;
        int before = gFailures;
        t.fn();
        std::cout << (gFailures == before ? "ok   " : "FAIL ") << t.name << "\n";
    }
    std::cout << "\n" << registry().size() << " tests, " << gChecks << " checks, " << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}

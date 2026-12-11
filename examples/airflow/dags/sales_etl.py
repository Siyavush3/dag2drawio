"""Classic Airflow DAG: operators, task groups, sensors, SQL files and inline SQL."""
from datetime import datetime

from airflow import DAG
from airflow.operators.bash import BashOperator
from airflow.operators.empty import EmptyOperator
from airflow.operators.trigger_dagrun import TriggerDagRunOperator
from airflow.providers.common.sql.operators.sql import SQLExecuteQueryOperator
from airflow.providers.postgres.operators.postgres import PostgresOperator
from airflow.sensors.external_task import ExternalTaskSensor
from airflow.utils.task_group import TaskGroup
from airflow.models.baseoperator import chain

default_args = {"owner": "data-team", "retries": 2}

with DAG(
    dag_id="sales_etl",
    description="Daily load of sales data into the warehouse",
    schedule="0 3 * * *",
    start_date=datetime(2024, 1, 1),
    catchup=False,
    tags=["sales", "dwh"],
    default_args=default_args,
    template_searchpath=["../sql"],
) as dag:
    start = EmptyOperator(task_id="start")

    wait_crm = ExternalTaskSensor(
        task_id="wait_for_crm_export",
        external_dag_id="crm_export",
        external_task_id="export_done",
    )

    with TaskGroup("extract") as extract:
        for source in ["orders", "customers", "products"]:
            BashOperator(
                task_id=f"download_{source}",
                bash_command=f"python /opt/etl/download.py --table {source}",
            )

    with TaskGroup(group_id="staging") as staging:
        load_orders = PostgresOperator(task_id="load_orders", sql="load_orders.sql")
        load_customers = SQLExecuteQueryOperator(
            task_id="load_customers",
            conn_id="dwh",
            sql="""
                INSERT INTO stg.customers (id, name, region)
                SELECT id, name, region FROM raw.customers WHERE updated_at >= '{{ ds }}'
            """,
        )

    build_marts = SQLExecuteQueryOperator(
        task_id="build_sales_mart",
        conn_id="dwh",
        sql="""
            CREATE TABLE mart.daily_sales AS
            SELECT o.order_date, c.region, SUM(o.amount) AS revenue
            FROM stg.orders o
            JOIN stg.customers c ON c.id = o.customer_id
            GROUP BY 1, 2
        """,
    )

    quality = BashOperator(task_id="data_quality_checks", bash_command="dbt test --select marts")
    notify = TriggerDagRunOperator(task_id="trigger_reporting", trigger_dag_id="reporting")
    end = EmptyOperator(task_id="end")

    start >> wait_crm >> extract >> staging
    load_orders >> load_customers
    chain(staging, build_marts, quality, [notify, end])

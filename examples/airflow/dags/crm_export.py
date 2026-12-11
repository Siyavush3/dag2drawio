"""DAG factory: several similar tasks created in a loop."""
from datetime import datetime

from airflow import DAG
from airflow.operators.empty import EmptyOperator
from airflow.operators.python import PythonOperator

TABLES = {
    "contacts": "crm.contacts",
    "deals": "crm.deals",
    "activities": "crm.activities",
}


def export_table(table_name: str) -> None:
    print(f"exporting {table_name}")


dag = DAG("crm_export", schedule="@daily", start_date=datetime(2024, 1, 1), catchup=False)

begin = EmptyOperator(task_id="begin", dag=dag)
done = EmptyOperator(task_id="export_done", dag=dag)

for name, table in TABLES.items():
    export = PythonOperator(
        task_id=f"export_{name}",
        python_callable=export_table,
        op_kwargs={"table_name": table},
        dag=dag,
    )
    begin >> export >> done

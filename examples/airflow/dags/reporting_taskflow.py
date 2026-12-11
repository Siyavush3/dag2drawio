"""TaskFlow API: @dag, @task, @task_group, dynamic task mapping and datasets."""
import pendulum

from airflow.datasets import Dataset
from airflow.decorators import dag, task, task_group

DAILY_SALES = Dataset("postgres://dwh/mart/daily_sales")
REPORT = Dataset("s3://reports/daily_sales.pdf")


@dag(
    dag_id="reporting",
    schedule=[DAILY_SALES],
    start_date=pendulum.datetime(2024, 1, 1, tz="UTC"),
    catchup=False,
    tags=["reporting"],
)
def reporting():
    @task
    def list_regions() -> list[str]:
        return ["north", "south", "east", "west"]

    @task
    def render_report(region: str) -> str:
        return f"/tmp/report_{region}.pdf"

    @task(outlets=[REPORT])
    def merge_reports(paths: list[str]) -> str:
        return "/tmp/report.pdf"

    @task_group(group_id="delivery")
    def deliver(report_path: str):
        @task.bash
        def upload(path: str) -> str:
            return f"aws s3 cp {path} s3://reports/"

        @task
        def send_email(path: str) -> None:
            pass

        uploaded = upload(report_path)
        uploaded >> send_email(report_path)

    regions = list_regions()
    pdfs = render_report.expand(region=regions)
    merged = merge_reports(pdfs)
    deliver(merged)


reporting()

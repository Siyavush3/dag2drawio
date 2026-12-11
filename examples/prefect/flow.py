"""Prefect flow: tasks called inside a @flow become a graph."""
from prefect import flow, task


@task
def extract() -> list[dict]:
    return [{"id": 1}]


@task
def transform(rows: list[dict]) -> list[dict]:
    return rows


@task
def load(rows: list[dict]) -> None:
    pass


@task
def notify() -> None:
    pass


@flow(name="nightly-sync")
def nightly_sync():
    rows = extract()
    clean = transform(rows)
    loaded = load.submit(clean)
    notify(wait_for=[loaded])


if __name__ == "__main__":
    nightly_sync()

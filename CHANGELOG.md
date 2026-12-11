# Changelog

All notable changes are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-12-11

First public release.

### Added
- Desktop app on Qt (Windows, Linux, macOS) with Russian and English interface:
  drag and drop, diagram preview with zoom, search and details of the selected
  shape, PNG export, "Open in draw.io". On Windows: "Document with dag2drawio"
  in the folder context menu (installer option).
- Command line tool `dag2drawio` for Windows, Linux and macOS.
- Three modes: DAGs and SQL, SQL only (`--sql-only`), DAGs only (`--dag-only`).
  `--task-sql` / `--no-task-sql` control the SQL inside tasks.
- Python analysis without running code: Airflow (DAG, operators, `@dag`, `@task`,
  TaskGroup, `>>`/`<<`, `chain`, `cross_downstream`, dynamic task mapping,
  ExternalTaskSensor, TriggerDagRunOperator, datasets and assets), Prefect
  (`@flow`, `@task`) and Dagster (`@op`, `@job`, `@graph`, `@asset`).
- SQL table lineage for many dialects, with CTEs, `MERGE`, `COPY`, `SELECT INTO`,
  T-SQL batches and dbt `ref()` / `source()`.
- Links from tasks to the tables their SQL reads and writes.
- Layered layout with crossing reduction, nested containers, legend, tooltips.
- Output formats: draw.io (one page or one page per DAG), Mermaid, JSON.
- Windows installer (x64 with Qt 6, x86 with Qt 5.15 for Windows 7), ZIP, DEB,
  TGZ packages and a macOS app.
- Documentation in Russian: `docs/ru`.

[1.0.0]: https://github.com/Siyavush3/dag2drawio/releases/tag/v1.0.0

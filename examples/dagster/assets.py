"""Dagster software-defined assets: dependencies come from parameter names."""
from dagster import asset


@asset
def raw_orders():
    return []


@asset
def raw_customers():
    return []


@asset
def cleaned_orders(raw_orders):
    return raw_orders


@asset
def customer_ltv(cleaned_orders, raw_customers):
    return {}


@asset(deps=[customer_ltv])
def ltv_dashboard():
    pass

{{ config(materialized='incremental', unique_key='customer_id') }}

with orders as (
    select * from {{ ref('stg_orders') }}
),

customers as (
    select * from {{ ref('stg_customers') }}
)

select
    c.customer_id,
    c.first_name,
    count(o.order_id) as order_count,
    sum(o.amount) as lifetime_value
from customers c
left join orders o on o.customer_id = c.customer_id
{% if is_incremental() %}
where o.order_id > (select max(order_id) from {{ this }})
{% endif %}
group by 1, 2

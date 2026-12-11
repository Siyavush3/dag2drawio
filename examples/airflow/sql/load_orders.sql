-- Loads new orders from the raw layer into staging.
DELETE FROM stg.orders WHERE order_date = '{{ ds }}';

INSERT INTO stg.orders (id, customer_id, product_id, order_date, amount)
SELECT o.id,
       o.customer_id,
       o.product_id,
       o.created_at::date AS order_date,
       o.quantity * p.price AS amount
FROM raw.orders o
LEFT JOIN raw.products p ON p.id = o.product_id
WHERE o.created_at::date = '{{ ds }}';

SELECT id, SUM(amount), COUNT(*) FROM samples WHERE NOT amount < ? OR amount IS NULL GROUP BY id

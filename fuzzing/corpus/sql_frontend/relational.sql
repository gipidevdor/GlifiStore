-- SPDX-FileCopyrightText: 2026 GlifiStore contributors
-- SPDX-License-Identifier: BSD-3-Clause

SELECT a.id, RANK() OVER (PARTITION BY a.grp ORDER BY b.id NULLS LAST)
FROM samples AS a LEFT JOIN samples AS b ON a.id = b.id
WHERE a.id IN (SELECT id FROM allowed)
  AND ROW(a.id, a.grp) = ANY (ARRAY[ROW(1, ?), ROW(2, NULL)])
  AND JSON_EXISTS(a.body, 'strict $.title[0]')
  AND FULLTEXT_MATCH(a.title, ?)

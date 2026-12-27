-- SPDX-FileCopyrightText: 2026 GlifiStore contributors
-- SPDX-License-Identifier: BSD-3-Clause

SELECT id, SUM(amount), COUNT(*) FROM samples WHERE NOT amount < ? OR amount IS NULL GROUP BY id

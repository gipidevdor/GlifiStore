-- SPDX-FileCopyrightText: 2026 GlifiStore contributors
-- SPDX-License-Identifier: BSD-3-Clause

UPDATE samples SET amount = amount + 1, name = 'updated' WHERE id <> 2

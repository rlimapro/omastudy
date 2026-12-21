-- A folder of material for the essays: the writing itself, and rounds of
-- prompts (M15 in docs/omastudy-painel/materiais.md).
ALTER TABLE material_folders ADD COLUMN essay INTEGER NOT NULL DEFAULT 0;

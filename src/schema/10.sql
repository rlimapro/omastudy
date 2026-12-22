-- What each part of a PDF teaches beyond its title (M21 in
-- docs/omastudy-painel/materiais.md): its technical terms and the headings of
-- its subparts, with their pages. Remade with the file; out of undo.
ALTER TABLE material_files ADD COLUMN indexed INTEGER NOT NULL DEFAULT 0;  -- 1 once its terms are in material_terms
CREATE TABLE material_terms (
  id         INTEGER PRIMARY KEY,
  file_id    INTEGER NOT NULL REFERENCES material_files(id) ON DELETE CASCADE,
  section_id INTEGER REFERENCES material_sections(id) ON DELETE CASCADE,  -- NULL: a file with no contents, whole
  term       TEXT NOT NULL,            -- as written: SAML, OAuth, "Tipos de Tokens"
  key        TEXT NOT NULL,            -- lower case; "#" ahead of a heading
  page       INTEGER NOT NULL,         -- the first page it is on
  count      INTEGER NOT NULL,
  heading    INTEGER NOT NULL DEFAULT 0 CHECK (heading IN (0,1))
) STRICT;
CREATE INDEX material_terms_file ON material_terms(file_id);
CREATE INDEX material_terms_section ON material_terms(section_id);
CREATE INDEX material_terms_key ON material_terms(key);

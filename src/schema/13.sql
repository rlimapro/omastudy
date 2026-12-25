-- The question notebooks of a topic on another site (TecConcursos), and what
-- each session did with them. All optional: the plan never depends on them.
ALTER TABLE topics ADD COLUMN bank_link TEXT;
ALTER TABLE topics ADD COLUMN bank_errors_link TEXT;
ALTER TABLE topics ADD COLUMN bank_total INTEGER CHECK (bank_total IS NULL OR bank_total > 0);
ALTER TABLE topics ADD COLUMN bank_total_on TEXT CHECK (bank_total_on IS NULL OR date(bank_total_on) IS bank_total_on);
ALTER TABLE sessions ADD COLUMN redone INTEGER CHECK (redone IS NULL OR redone >= 0);
ALTER TABLE sessions ADD COLUMN redone_wrong INTEGER CHECK (redone_wrong IS NULL OR redone_wrong >= 0);
ALTER TABLE sessions ADD COLUMN new_errors INTEGER CHECK (new_errors IS NULL OR new_errors >= 0);

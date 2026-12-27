-- The board that set each question, when an imported exam tells it.
ALTER TABLE question_results ADD COLUMN board TEXT;
-- When a topic's last reinforcement ended: the next waits, and says it's a repeat.
ALTER TABLE topic_memory ADD COLUMN reinforced_on TEXT CHECK (reinforced_on IS NULL OR date(reinforced_on) IS reinforced_on);

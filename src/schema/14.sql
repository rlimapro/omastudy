-- Questions logged after the day's focuses: extra work. They count in the
-- totals and the streak, never against the plan or the cycle.
ALTER TABLE sessions ADD COLUMN is_extra INTEGER NOT NULL DEFAULT 0 CHECK (is_extra IN (0, 1));

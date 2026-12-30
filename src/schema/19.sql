-- A subject outside the last notice: 'bet' is planned as any other; 'high',
-- 'medium' or 'low' is only likely to come, and weighs by that. NULL: in it.
ALTER TABLE plan_subjects ADD COLUMN guess TEXT CHECK (guess IS NULL OR guess IN ('bet','high','medium','low'));

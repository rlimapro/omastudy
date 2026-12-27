-- When the exam date came to be known (the notice): the final stretch is a
-- share of the time from then. Plans that had a date from the start keep it.
ALTER TABLE plans ADD COLUMN exam_known_on TEXT CHECK (exam_known_on IS NULL OR date(exam_known_on) IS exam_known_on);
UPDATE plans SET exam_known_on = start_on WHERE exam_on IS NOT NULL;
-- What the notice changed, shown once on the Today page until dismissed.
ALTER TABLE plans ADD COLUMN notice_summary TEXT CHECK (notice_summary IS NULL OR json_valid(notice_summary));
-- Questions of a mock exam from subjects outside the plan (an old exam of
-- another contest): counted, kept out of every measure.
ALTER TABLE mock_exams ADD COLUMN outside_count INTEGER NOT NULL DEFAULT 0 CHECK (outside_count >= 0);

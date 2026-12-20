-- Whether the exam's notice (edital) is out. Before it, the plan follows an
-- old one, and everything in it is a guess at the next.
ALTER TABLE plans ADD COLUMN notice_out INTEGER NOT NULL DEFAULT 0 CHECK (notice_out IN (0,1));
UPDATE plans SET notice_out = 1 WHERE exam_on IS NOT NULL;

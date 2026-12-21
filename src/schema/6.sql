-- The exam that is the final goal. Another one may take the focus for a
-- while; then what is known for this one is still reviewed, and the app
-- offers to come back to it once the other exam has passed.
ALTER TABLE plans ADD COLUMN is_goal INTEGER NOT NULL DEFAULT 0 CHECK (is_goal IN (0,1));
UPDATE plans SET is_goal = 1 WHERE is_active = 1;

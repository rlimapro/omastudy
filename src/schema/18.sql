-- The date a plan with no exam date yet wants all of it seen by (a profile).
ALTER TABLE plans ADD COLUMN horizon_on TEXT CHECK (horizon_on IS NULL OR date(horizon_on) IS horizon_on);

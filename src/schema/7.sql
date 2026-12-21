-- The order in which the topics of a subject are best learned, 1 first. It is
-- of the topic, not of a plan: what comes before what doesn't change with the
-- exam. Without one, the weight in the exam decides, as before.
ALTER TABLE topics ADD COLUMN learn_order INTEGER CHECK (learn_order > 0);

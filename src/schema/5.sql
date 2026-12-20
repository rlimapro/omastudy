-- The study material was taken out of the app: it is read elsewhere.
DROP TABLE annotations;
DROP TABLE materials;
DROP TABLE sources;
DELETE FROM app_state WHERE key = 'materialConsent';

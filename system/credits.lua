-- Credits shown on the home screen under Settings > CREDITS.
-- The system palettes and their authors are NOT listed here: the home screen reads them from the console itself,
-- so that page always matches the real palette list (data/palettes.txt).
-- To add a person or a project: add a line { "what", "who, licence or role" } to a section, or add a new section.
-- Keep each text short: a line is about 27 capital letters wide. Plain ASCII only.
return {
  { title = "SOUND", items = {
    { "Instrument bank", "PLACEHOLDER. Credits for the final bank will be listed here." },
  } },
  { title = "SOFTWARE", items = {
    { "Lua 5.4", "PUC-Rio, MIT license" },
    { "ESP-IDF", "Espressif, Apache 2.0" },
    { "ES8311 audio driver", "Espressif, Apache 2.0" },
  } },
}

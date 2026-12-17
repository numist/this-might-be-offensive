-- Most favorited sort (see FAVORITES in DEPLOYING).
--
-- counts favorites per upload for the images and discussions lists' "most
-- favorited" sort (core_getuploads() favorites_desc). Additive; run it
-- BEFORE the code deploy, after 2026-12-16.sql. Not safe to run twice (the
-- key would already exist).
ALTER TABLE offensive_favorites ADD KEY fileid (fileid);

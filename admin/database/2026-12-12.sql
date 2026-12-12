-- Changing the vote of a comment you can still edit (see COMMENT EDITING in
-- DEPLOYING).
--
-- offensive_comment_revisions.vote is the vote a comment had at that
-- revision: 'none' for no vote. NULL is a row written before votes could
-- change, which had the same vote as the next version, so no backfill is
-- needed and the order against the code deploy doesn't matter.
--
-- Additive: run this BEFORE the code deploy. The table is small (it only has
-- edits since 2026-12-11). Not safe to run twice (the column would already
-- exist).
ALTER TABLE offensive_comment_revisions
	ADD COLUMN vote enum('this is good','this is bad','none') DEFAULT NULL AFTER comment;

-- When each upload's newest comment with text was posted, for sorting the
-- images list by latest comment (core_getuploads()'s commented_desc).  A vote
-- alone doesn't count, so this isn't offensive_count_cache.timestamp, which
-- any comment or vote moves.
--
-- Additive: run it BEFORE deploying the code, which selects the column.
--
-- Adding a nullable column is instant on MariaDB 10.11 and the index builds
-- online, so the site keeps running.  The column starts out NULL, which the
-- sort reads as "no comments", so after deploying, fill it in for older
-- uploads with admin/lastCommentBackfill.php (a batch at a time, safe to stop
-- and run again).  New comments set it as they're posted.

ALTER TABLE offensive_count_cache ADD COLUMN last_comment datetime DEFAULT NULL,
                                  ADD KEY ca_last_comment (last_comment);

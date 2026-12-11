-- Comment editing (see COMMENT EDITING in DEPLOYING).
--
-- offensive_comments.comment stays the current text. edited_at is when it
-- was last edited (NULL if never) and revision counts the edits. NULL DEFAULT
-- NULL keeps edited_at from updating itself the way timestamp does.
--
-- Additive: run this BEFORE the code deploy. ALGORITHM=INSTANT makes the
-- ALTER fail straight away rather than copy the table if it can't be done in
-- place; take a backup first anyway (see DEPLOYING). The ALTER is not safe to
-- run twice (the columns would already exist); the CREATE is.
ALTER TABLE offensive_comments
	ADD COLUMN edited_at timestamp NULL DEFAULT NULL,
	ADD COLUMN revision smallint unsigned NOT NULL DEFAULT 0,
	ALGORITHM=INSTANT;

-- the text a comment had before each edit. revision n is the text the
-- comment had while offensive_comments.revision was n, written at created by
-- user_ip. a row whose revision isn't below the comment's current revision is
-- left over from a save that didn't land, and is never shown. id orders the
-- rows for admin/commentSearchSync.php.
CREATE TABLE IF NOT EXISTS offensive_comment_revisions (
	id int(11) NOT NULL AUTO_INCREMENT,
	commentid int(11) NOT NULL,
	revision smallint unsigned NOT NULL,
	comment text NOT NULL,
	created timestamp NULL DEFAULT NULL,
	user_ip varchar(45) DEFAULT NULL,
	PRIMARY KEY (id),
	UNIQUE KEY commentid_revision (commentid, revision)
) ENGINE=InnoDB DEFAULT CHARSET=latin1;

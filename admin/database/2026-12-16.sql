-- Favorites (see FAVORITES in DEPLOYING).
--
-- a user's favorite uploads and discussions. created orders their list,
-- newest favorite first, which the userid_created key serves. the fileid
-- key serves counting an upload's favorites (the "most favorited" sort).
-- the primary key keeps a favorite from being stored twice.
--
-- Additive: a new, empty table. Run it BEFORE the code deploy. Safe to run
-- twice.
CREATE TABLE IF NOT EXISTS offensive_favorites (
	userid int(11) NOT NULL,
	fileid int(11) NOT NULL,
	created timestamp NOT NULL DEFAULT current_timestamp(),
	PRIMARY KEY (userid, fileid),
	KEY userid_created (userid, created),
	KEY fileid (fileid)
) ENGINE=InnoDB DEFAULT CHARSET=latin1;

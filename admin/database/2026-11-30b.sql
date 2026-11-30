-- Unread @mentions: one row per user mentioned in a comment, deleted when that
-- user opens the thread (User::clearSubscription()), so the table only ever
-- holds what is unread. core_unreadcomments() lists these alongside
-- subscriptions.
--
-- Additive: run it BEFORE deploying the code, which reads and writes the table.
--
-- A new empty table, so it's instant. No backfill: mentions posted before the
-- deploy shouldn't show up as unread.

CREATE TABLE offensive_mentions (
  userid int(11) NOT NULL,
  fileid int(11) NOT NULL,
  commentid int(11) NOT NULL,
  PRIMARY KEY (userid, commentid),
  KEY userid_fileid (userid, fileid)
) ENGINE=InnoDB DEFAULT CHARSET=latin1;

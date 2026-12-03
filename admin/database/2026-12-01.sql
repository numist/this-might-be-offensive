-- Mention notifications: who asked to hear about new @mentions away from the
-- site, and when they last did. admin/mentionNotify.php (cron) reads it, and
-- the settings page writes it. offensive/assets/mentionNotify.inc has the rest.
--
-- email: 1 when the user wants a mention email.
-- last_commentid: the newest mention (offensive_mentions.commentid) already
--   told about, so a mention is only ever in one notification.
-- last_sent: when the last notification went out. a user gets at most one a
--   day, however many channels they turned on.
--
-- Additive: run it BEFORE deploying the code, which reads and writes the table.
-- A new empty table, so it's instant.

CREATE TABLE offensive_mention_notify (
  userid int(11) NOT NULL,
  email tinyint(1) NOT NULL DEFAULT 0,
  last_commentid int(11) NOT NULL DEFAULT 0,
  last_sent datetime DEFAULT NULL,
  PRIMARY KEY (userid)
) ENGINE=InnoDB DEFAULT CHARSET=latin1;

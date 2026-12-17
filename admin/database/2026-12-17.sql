-- Notification emails can also tell users about unread comments in threads
-- they're subscribed to and about new discussion topics, not only @mentions.
-- offensive_mention_notify keeps its name: it's the same one email a day.
--
-- unread: 1 when the user wants to hear about unread comments.
-- topics: 1 when the user wants to hear about new discussions.
-- last_unread_commentid: the newest unread comment already told about, so a
--   thread is only the reason for an email once per new comment.
-- last_topicid: the newest discussion (offensive_uploads.id) already told
--   about.
--
-- Additive: run it BEFORE deploying the code, which reads and writes these
-- columns. The table only has a row per user who touched the setting, so it's
-- instant.

ALTER TABLE offensive_mention_notify
  ADD COLUMN unread tinyint(1) NOT NULL DEFAULT 0 AFTER email,
  ADD COLUMN topics tinyint(1) NOT NULL DEFAULT 0 AFTER unread,
  ADD COLUMN last_unread_commentid int(11) NOT NULL DEFAULT 0 AFTER last_commentid,
  ADD COLUMN last_topicid int(11) NOT NULL DEFAULT 0 AFTER last_unread_commentid;

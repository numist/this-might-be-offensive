<?php
/* sends notification emails: one email to each user who turned any on, has
 * something new they haven't been told about (a mention, an unread comment in
 * a subscribed thread, a new discussion), and hasn't had one in the last day.
 * see offensive/assets/mentionNotify.inc.
 *
 * usage: php admin/mentionNotify.php /path/to/webroot
 *
 * cron runs it every 10 minutes, on one host (see MENTION NOTIFICATIONS in
 * DEPLOYING). sandbox and prod share the database, and each send is claimed
 * with a conditional UPDATE first, so a second host running it can't send
 * anything twice, but it would mail from that host's setup. */

if(php_sapi_name() != "cli") {
	echo "this script can only be run from the command line\n";
	exit(1);
}
if($argc != 2 || !is_dir($argv[1])) {
	echo "usage: php ".$argv[0]." /path/to/webroot\n";
	exit(1);
}

set_include_path(rtrim($argv[1], "/"));
// not header.inc: it starts a session and redirects anything that isn't https.
require("admin/mysqlConnectionInfo.inc");
$link = openDbConnection();
require("offensive/assets/validationFunctions.inc");
require("offensive/assets/mentionNotify.inc");
require("offensive/assets/commentEdit.inc");

function query($sql)
{
	global $link;
	if(!($result = mysqli_query($link, $sql))) {
		fwrite(STDERR, mysqli_error($link)."\n");
		exit(1);
	}
	return $result;
}

$interval = MENTION_NOTIFY_INTERVAL;

// a comment that can still be edited waits, so the email quotes its final
// text: until its last edit can no longer be saved, and, with the cap on
// starting an edit, until that's past too. comment ids roughly follow
// posting times, so a mention that waits doesn't fall behind last_commentid.
$settled = "";
if(commentEditWindow() > 0) {
	$open = commentEditWindow() + commentEditSession();
	$settled = "AND COALESCE(c.edited_at, c.timestamp) <= NOW() - INTERVAL $open SECOND";
	if(commentEditMaxAge() > 0) {
		$settled .= " AND c.timestamp <= NOW() - INTERVAL ".(commentEditMaxAge() + commentEditSession())." SECOND";
	}
}
// away is worked out by the database: this script doesn't load header.inc, so
// PHP's timezone here is the CLI default, not the one the database's
// timestamps are in, and PHP reading last_visit itself can be hours off.
$due = query("SELECT n.*, u.username, u.email AS address, u.timestamp AS last_visit,
                     TIMESTAMPDIFF(SECOND, u.timestamp, NOW()) AS away
              FROM offensive_mention_notify n
              JOIN users u ON u.userid = n.userid AND u.account_status IN ('normal', 'admin')
              WHERE (n.email = 1 OR n.unread = 1 OR n.topics = 1)
                AND (n.last_sent IS NULL OR n.last_sent <= NOW() - INTERVAL $interval)");

function rows($result)
{
	$rows = array();
	while($row = mysqli_fetch_assoc($result)) $rows[] = $row;
	return $rows;
}

function one($sql)
{
	$row = mysqli_fetch_row(query($sql));
	return $row ? $row[0] : null;
}

/* the first comment id posted after $time. comment ids follow posting times,
 * and there's no index on offensive_comments.timestamp, so this is a binary
 * search on the primary key: a few dozen lookups instead of a table scan. */
function firstCommentAfter($time)
{
	$time = sqlEscape($time);
	$lo = (int)one("SELECT MIN(id) FROM offensive_comments");
	$hi = (int)one("SELECT MAX(id) FROM offensive_comments") + 1;
	while($lo < $hi) {
		$mid = intdiv($lo + $hi, 2);
		$row = mysqli_fetch_row(query("SELECT id, timestamp > '$time' FROM offensive_comments
		                               WHERE id >= $mid ORDER BY id LIMIT 1"));
		if(!$row) { $hi = $mid; continue; }
		if($row[1]) $hi = $mid;
		else $lo = (int)$row[0] + 1;
	}
	return $lo;
}

$sent = 0;
while($user = mysqli_fetch_assoc($due)) {
	$userid = (int)$user["userid"];
	$lastMention = (int)$user["last_commentid"];
	$lastUnread = (int)$user["last_unread_commentid"];
	$lastTopic = (int)$user["last_topicid"];
	$lastVisit = sqlEscape($user["last_visit"]);
	$notSquelched = "NOT EXISTS (SELECT 1 FROM offensive_squelch s WHERE s.userid = $userid AND s.squelched = %s)";

	// mentions: unread, new since the last one, in a live upload, and not from
	// someone they've squelched since.
	$mentions = array();
	$newestMention = $lastMention;
	if($user["email"]) {
		$newestMention = (int)one("SELECT COALESCE(MAX(m.commentid), $lastMention)
		                           FROM offensive_mentions m
		                           JOIN offensive_comments c ON c.id = m.commentid
		                           WHERE m.userid = $userid AND m.commentid > $lastMention $settled");
		if($newestMention > $lastMention) {
			$mentions = rows(query("SELECT m.commentid, m.fileid, c.comment, cu.username AS commenter, up.filename
			                        FROM offensive_mentions m
			                        JOIN offensive_comments c ON c.id = m.commentid
			                        JOIN users cu ON cu.userid = c.userid
			                        JOIN offensive_uploads up ON up.id = m.fileid AND up.status = 'normal'
			                        WHERE m.userid = $userid AND m.commentid > $lastMention
			                          AND m.commentid <= $newestMention $settled
			                          AND ".sprintf($notSquelched, "c.userid")."
			                        ORDER BY m.commentid"));
		}
	}

	// unread comments: every subscribed thread with unread text comments from
	// people they haven't squelched, latest first. only a comment newer than
	// the last email's makes a reason to send, but the email lists them all.
	$unread = array();
	$newestUnread = $lastUnread;
	if($user["unread"]) {
		$unread = rows(query("SELECT s.fileid, up.filename, s.commentid AS first_unread,
		                             COUNT(*) AS new_comments, MAX(c.id) AS newest
		                      FROM offensive_subscriptions s
		                      JOIN offensive_uploads up ON up.id = s.fileid AND up.status = 'normal'
		                      JOIN offensive_comments c ON c.fileid = s.fileid AND c.id >= s.commentid
		                        AND c.comment <> '' AND c.userid <> $userid
		                      WHERE s.userid = $userid AND s.commentid IS NOT NULL
		                        AND ".sprintf($notSquelched, "up.userid")."
		                        AND ".sprintf($notSquelched, "c.userid")."
		                      GROUP BY s.fileid
		                      ORDER BY newest DESC"));
		foreach($unread as $t) $newestUnread = max($newestUnread, (int)$t["newest"]);
	}

	// discussions: new since the last email (or since they turned these on),
	// and not their own or from someone they've squelched. not filtered by
	// their last visit: users.timestamp moves on RSS and API token requests
	// too, so a feed reader would hide every one.
	$topics = array();
	$newestTopic = $lastTopic;
	if($user["topics"]) {
		$newestTopic = (int)one("SELECT COALESCE(MAX(id), $lastTopic) FROM offensive_uploads
		                         WHERE type = 'topic' AND id > $lastTopic");
		if($newestTopic > $lastTopic) {
			$topics = rows(query("SELECT up.id, up.filename, u.username AS uploader
			                      FROM offensive_uploads up
			                      JOIN users u ON u.userid = up.userid
			                      WHERE up.type = 'topic' AND up.status = 'normal'
			                        AND up.id > $lastTopic AND up.id <= $newestTopic
			                        AND up.userid <> $userid
			                        AND ".sprintf($notSquelched, "up.userid")."
			                      ORDER BY up.id"));
		}
	}

	$address = $user["address"];
	$reason = count($mentions) > 0 || $newestUnread > $lastUnread || count($topics) > 0;
	if(!$reason || !isValidEmailFormat($address)) {
		// nothing to send, or nowhere to send it. move past what was looked
		// at without counting it as the day's notification. an unread thread
		// stays a reason until it's read or an email goes out.
		if($newestMention > $lastMention || $newestTopic > $lastTopic) {
			query("UPDATE offensive_mention_notify SET last_commentid = $newestMention, last_topicid = $newestTopic
			       WHERE userid = $userid AND last_commentid = $lastMention AND last_topicid = $lastTopic");
		}
		continue;
	}

	// claim the send, so another copy of this script that read the same row
	// can't send it too.
	query("UPDATE offensive_mention_notify
	       SET last_commentid = $newestMention, last_unread_commentid = $newestUnread,
	           last_topicid = $newestTopic, last_sent = NOW()
	       WHERE userid = $userid AND last_commentid = $lastMention
	         AND last_unread_commentid = $lastUnread AND last_topicid = $lastTopic
	         AND (last_sent IS NULL OR last_sent <= NOW() - INTERVAL $interval)");
	if(mysqli_affected_rows($link) != 1) continue;

	// what's been posted since their last visit
	$uploads = (int)one("SELECT COUNT(*) FROM offensive_uploads
	                     WHERE timestamp > '$lastVisit' AND status = 'normal'
	                       AND type IN ('image', 'audio', 'video')");
	$comments = (int)one("SELECT COUNT(*) FROM offensive_comments
	                      WHERE id >= ".firstCommentAfter($user["last_visit"])." AND comment <> ''");

	$part = function($rows) {
		return count($rows) ? array(array_slice($rows, 0, MENTION_NOTIFY_LIST), count($rows)) : null;
	};
	if(!mentionSendEmail($address, $user["username"], $part($mentions), $part($unread), $part($topics),
	                     array(date("Y-m-d H:i:s", time() - (int)$user["away"]), $uploads, $comments), $userid)) {
		fwrite(STDERR, "mail() refused the notification email for user $userid\n");
		// put it back so the next run tries again
		$lastSent = $user["last_sent"] === null ? "NULL" : "'".sqlEscape($user["last_sent"])."'";
		query("UPDATE offensive_mention_notify
		       SET last_commentid = $lastMention, last_unread_commentid = $lastUnread,
		           last_topicid = $lastTopic, last_sent = $lastSent
		       WHERE userid = $userid AND last_commentid = $newestMention
		         AND last_unread_commentid = $newestUnread AND last_topicid = $newestTopic");
		continue;
	}
	$sent++;
}

if($sent > 0) echo "sent $sent notification email".($sent == 1 ? "" : "s")."\n";
?>
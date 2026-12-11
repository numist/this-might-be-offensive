<?php
/* sends mention notifications: one email to each user who turned them on, has
 * mentions they haven't been told about or read yet, and hasn't had one in the
 * last day. see offensive/assets/mentionNotify.inc.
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
$due = query("SELECT n.userid, n.last_commentid, n.last_sent, u.username, u.email,
                     MAX(m.commentid) AS newest
              FROM offensive_mention_notify n
              JOIN users u ON u.userid = n.userid AND u.account_status IN ('normal', 'admin')
              JOIN offensive_mentions m ON m.userid = n.userid AND m.commentid > n.last_commentid
              JOIN offensive_comments c ON c.id = m.commentid
              WHERE n.email = 1 $settled
                AND (n.last_sent IS NULL OR n.last_sent <= NOW() - INTERVAL $interval)
              GROUP BY n.userid");

$sent = 0;
while($user = mysqli_fetch_assoc($due)) {
	$userid = (int)$user["userid"];
	$last = (int)$user["last_commentid"];
	$newest = (int)$user["newest"];

	// the mentions to tell them about: unread, new since the last one, in a
	// live upload, and not from someone they've squelched since.
	$result = query("SELECT m.commentid, m.fileid, c.comment, cu.username AS commenter, up.filename
	                 FROM offensive_mentions m
	                 JOIN offensive_comments c ON c.id = m.commentid
	                 JOIN users cu ON cu.userid = c.userid
	                 JOIN offensive_uploads up ON up.id = m.fileid AND up.status = 'normal'
	                 WHERE m.userid = $userid AND m.commentid > $last AND m.commentid <= $newest $settled
	                   AND NOT EXISTS (SELECT 1 FROM offensive_squelch s
	                                   WHERE s.userid = $userid AND s.squelched = c.userid)
	                 ORDER BY m.commentid");
	$mentions = array();
	while($row = mysqli_fetch_assoc($result)) $mentions[] = $row;

	$address = $user["email"];
	if(count($mentions) == 0 || !isValidEmailFormat($address)) {
		// nothing to send, or nowhere to send it. move past these mentions
		// without counting it as the day's notification.
		query("UPDATE offensive_mention_notify SET last_commentid = $newest
		       WHERE userid = $userid AND last_commentid = $last");
		continue;
	}

	// claim the send, so another copy of this script that read the same row
	// can't send it too.
	query("UPDATE offensive_mention_notify SET last_commentid = $newest, last_sent = NOW()
	       WHERE userid = $userid AND last_commentid = $last
	         AND (last_sent IS NULL OR last_sent <= NOW() - INTERVAL $interval)");
	if(mysqli_affected_rows($link) != 1) continue;

	if(!mentionSendEmail($address, $user["username"], array_slice($mentions, 0, MENTION_NOTIFY_LIST),
	                     count($mentions), $userid)) {
		fwrite(STDERR, "mail() refused the mention email for user $userid\n");
		// put it back so the next run tries again
		$lastSent = $user["last_sent"] === null ? "NULL" : "'".sqlEscape($user["last_sent"])."'";
		query("UPDATE offensive_mention_notify SET last_commentid = $last, last_sent = $lastSent
		       WHERE userid = $userid AND last_commentid = $newest");
		continue;
	}
	$sent++;
}

if($sent > 0) echo "sent $sent mention notification".($sent == 1 ? "" : "s")."\n";
?>
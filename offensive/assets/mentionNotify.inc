<?php
/* notification emails: telling users what they missed while they're away
 * from the site. each user picks what they hear about on the settings page:
 * new @mentions, unread comments in threads they're subscribed to, and new
 * discussion topics. admin/mentionNotify.php (cron) sends them, and
 * offensive/mentionUnsubscribe.php turns them all off from an email.
 *
 * whatever they picked comes in one email, at most one a day
 * (MENTION_NOTIFY_INTERVAL). the first new thing after a quiet day goes out on
 * the next cron run; things after that wait until the day is up and go out
 * together. a mention or unread comment read on the site before then is gone
 * from offensive_mentions or offensive_subscriptions, so it's never sent.
 * discussions are every one posted since the last email.
 *
 * every email starts with a line of what's been posted since the user's last
 * visit (users.timestamp, which RSS and API token requests move too).
 *
 * state is in offensive_mention_notify (admin/database/2026-12-01.sql and
 * 2026-12-17.sql). */

require_once("offensive/assets/functions.inc");

const MENTION_NOTIFY_INTERVAL = "1 DAY";
// the most items one email lists of each kind; the rest are a count.
const MENTION_NOTIFY_LIST = 10;
// links in notifications. the cron job has no request to take a host from.
const MENTION_NOTIFY_SITE = "https://thismight.be";

/* the user's row, or the defaults for a user who never turned anything on */
function mentionNotifySettings($userid)
{
	$userid = (int)$userid;
	$row = mysqli_fetch_assoc(tmbo_query("SELECT * FROM offensive_mention_notify WHERE userid = $userid"));
	return $row ? $row : array("userid" => $userid, "email" => 0, "unread" => 0, "topics" => 0,
	                           "last_commentid" => 0, "last_unread_commentid" => 0,
	                           "last_topicid" => 0, "last_sent" => null);
}

/* sets which emails $userid wants: @mentions, unread comments, new topics.
 *
 * turning one on starts from now, so nothing from before they asked is the
 * reason for an email. it's all still unread on the site, and an email that
 * goes out for something newer lists unread threads from before too. */
function mentionNotifySetChoices($userid, $mentions, $unread, $topics)
{
	if(TMBO::readonly()) return;
	$userid = (int)$userid;
	$mentions = $mentions ? 1 : 0;
	$unread = $unread ? 1 : 0;
	$topics = $topics ? 1 : 0;
	// the cursors are set before the switches, since MariaDB applies these
	// left to right and the IF()s need the old switches.
	tmbo_query("INSERT INTO offensive_mention_notify
	              (userid, email, unread, topics, last_commentid, last_unread_commentid, last_topicid)
	            VALUES ($userid, $mentions, $unread, $topics,
	              (SELECT COALESCE(MAX(commentid), 0) FROM offensive_mentions WHERE userid = $userid),
	              (SELECT COALESCE(MAX(id), 0) FROM offensive_comments),
	              (SELECT COALESCE(MAX(id), 0) FROM offensive_uploads WHERE type = 'topic'))
	            ON DUPLICATE KEY UPDATE
	              last_commentid = IF(VALUES(email) AND NOT email, VALUES(last_commentid), last_commentid),
	              last_unread_commentid = IF(VALUES(unread) AND NOT unread, VALUES(last_unread_commentid), last_unread_commentid),
	              last_topicid = IF(VALUES(topics) AND NOT topics, VALUES(last_topicid), last_topicid),
	              email = VALUES(email), unread = VALUES(unread), topics = VALUES(topics)");
}

/* turns every notification email off for $userid */
function mentionNotifyStop($userid)
{
	if(TMBO::readonly()) return;
	$userid = (int)$userid;
	tmbo_query("UPDATE offensive_mention_notify SET email = 0, unread = 0, topics = 0 WHERE userid = $userid");
}

/* the code in an email's unsubscribe link. it never expires, since people
 * unsubscribe from old emails too.
 *
 * keyed with pwreset_salt rather than a key of its own, like the email change
 * code, so deploying this needs no new secret. the "mention-unsubscribe" prefix
 * keeps it from matching anything else made with that key. */
function mentionUnsubscribeCode($userid)
{
	return hash_hmac("sha256", "mention-unsubscribe\n".(int)$userid, tmbo_secret("pwreset_salt"));
}

function mentionUnsubscribeLink($userid)
{
	return MENTION_NOTIFY_SITE."/offensive/mentionUnsubscribe.php?u=".(int)$userid.
	       "&c=".mentionUnsubscribeCode($userid);
}

/* one line of comment text for a notification, at most $max characters.
 * comments are stored as typed, so there's no markup to strip. */
function mentionExcerpt($text, $max)
{
	$text = trim(preg_replace('/\s+/u', " ", $text));
	if(mb_strlen($text, "UTF-8") <= $max) return $text;
	return rtrim(mb_substr($text, 0, $max - 1, "UTF-8"))."…";
}

function mentionNotifyPlural($n, $one, $many = null)
{
	return number_format($n)." ".($n == 1 ? $one : ($many === null ? $one."s" : $many));
}

function mentionNotifyCommentLink($fileid, $commentid)
{
	return MENTION_NOTIFY_SITE."/offensive/?c=comments&fileid=".(int)$fileid.
	       "&comment=".(int)$commentid."#".(int)$commentid;
}

/* the email for a user. each part is null if the user didn't ask for it or
 * there's nothing in it, or array(rows, total), with at most
 * MENTION_NOTIFY_LIST rows:
 *
 * $mentions: commentid, fileid, comment, commenter, filename; oldest first.
 * $unread: fileid, filename, first_unread, new_comments; latest first.
 * $topics: id, filename, uploader; oldest first.
 *
 * $stats is array(last visit, uploads, comments) or null.
 * returns array(subject, body). */
function mentionEmail($username, $mentions, $unread, $topics, $stats, $userid)
{
	$parts = array();
	if($mentions) $parts[] = mentionNotifyPlural($mentions[1], "new mention");
	if($unread) $parts[] = mentionNotifyPlural($unread[1], "unread thread");
	if($topics) $parts[] = mentionNotifyPlural($topics[1], "new discussion");

	if($mentions && !$unread && !$topics && $mentions[1] == 1) {
		$subject = $mentions[0][0]["commenter"]." mentioned you";
	} else if($topics && !$mentions && !$unread && $topics[1] == 1) {
		$subject = "new discussion: ".$topics[0][0]["filename"];
	} else if(count($parts) > 1) {
		$last = array_pop($parts);
		$subject = implode(", ", $parts)." and ".$last;
	} else {
		$subject = $parts[0];
	}
	$subject .= " on [this might be offensive]";

	$body = "";
	if($stats && ($stats[1] > 0 || $stats[2] > 0)) {
		$body .= "Since you were last here ".time_ago($stats[0])." ago: ".
		         mentionNotifyPlural($stats[1], "new upload")." and ".
		         mentionNotifyPlural($stats[2], "new comment").".\n\n\n";
	}

	if($mentions) {
		foreach($mentions[0] as $m) {
			$body .= $m["commenter"]." mentioned you in \"".$m["filename"]."\":\n\n";
			$body .= "  ".mentionExcerpt($m["comment"], 200)."\n";
			$body .= "  ".mentionNotifyCommentLink($m["fileid"], $m["commentid"])."\n\n\n";
		}
		if($mentions[1] > count($mentions[0])) {
			$body .= "...and ".($mentions[1] - count($mentions[0]))." more. They're all in your unread comments.\n\n\n";
		}
	}

	if($unread) {
		$body .= "Unread comments in threads you're subscribed to:\n\n";
		foreach($unread[0] as $t) {
			$body .= "  \"".$t["filename"]."\": ".mentionNotifyPlural($t["new_comments"], "new comment")."\n";
			$body .= "  ".mentionNotifyCommentLink($t["fileid"], $t["first_unread"])."\n\n";
		}
		if($unread[1] > count($unread[0])) {
			$body .= "  ...and ".($unread[1] - count($unread[0]))." more threads.\n\n";
		}
		$body .= "\n";
	}

	if($topics) {
		$body .= "New discussions:\n\n";
		foreach($topics[0] as $t) {
			$body .= "  \"".$t["filename"]."\" by ".$t["uploader"]."\n";
			$body .= "  ".MENTION_NOTIFY_SITE."/offensive/?c=comments&fileid=".(int)$t["id"]."\n\n";
		}
		if($topics[1] > count($topics[0])) {
			$body .= "  ...and ".($topics[1] - count($topics[0]))." more.\n\n";
		}
		$body .= "\n";
	}

	$body .= "-- \n";
	$body .= "You get at most one of these a day. ";
	$body .= "Choose what they tell you about in your settings:\n".MENTION_NOTIFY_SITE."/offensive/?c=settings\n\n";
	$body .= "Or stop these emails for $username with one click:\n".mentionUnsubscribeLink($userid)."\n";

	return array($subject, $body);
}

/* sends $userid's email. false if mail() refused it. */
function mentionSendEmail($address, $username, $mentions, $unread, $topics, $stats, $userid)
{
	list($subject, $body) = mentionEmail($username, $mentions, $unread, $topics, $stats, $userid);
	$unsubscribe = mentionUnsubscribeLink($userid);
	$headers = array(
		"From" => "offensive@thismight.be (this might be offensive)",
		"Content-Type" => "text/plain; charset=UTF-8",
		"Content-Transfer-Encoding" => "8bit",
		// RFC 8058 one-click unsubscribe: mail clients POST to the link.
		"List-Unsubscribe" => "<$unsubscribe>",
		"List-Unsubscribe-Post" => "List-Unsubscribe=One-Click",
		// keeps vacation replies away
		"Auto-Submitted" => "auto-generated",
	);
	return mail($address, mb_encode_mimeheader($subject, "UTF-8", "Q"), $body, $headers);
}

?>

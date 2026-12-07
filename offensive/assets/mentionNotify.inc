<?php
/* mention notifications: telling users about new @mentions while they're away
 * from the site. the settings page turns them on, admin/mentionNotify.php (cron)
 * sends them, and offensive/mentionUnsubscribe.php turns them off from an email.
 *
 * a user gets at most one notification a day (MENTION_NOTIFY_INTERVAL). the
 * first mention after a quiet day goes out on the next cron run; mentions after
 * that wait until the day is up and go out together. a mention read on the site
 * before then is gone from offensive_mentions, so it's never sent.
 *
 * state is in offensive_mention_notify (admin/database/2026-12-01.sql). */

require_once("offensive/assets/functions.inc");

const MENTION_NOTIFY_INTERVAL = "1 DAY";
// the most mentions one notification lists; the rest are a count.
const MENTION_NOTIFY_LIST = 10;
// links in notifications. the cron job has no request to take a host from.
const MENTION_NOTIFY_SITE = "https://thismight.be";

/* the user's row, or the defaults for a user who never turned anything on */
function mentionNotifySettings($userid)
{
	$userid = (int)$userid;
	$row = mysqli_fetch_assoc(tmbo_query("SELECT * FROM offensive_mention_notify WHERE userid = $userid"));
	return $row ? $row : array("userid" => $userid, "email" => 0, "last_commentid" => 0, "last_sent" => null);
}

/* turns email notifications on or off for $userid.
 *
 * turning them on starts from the user's newest mention, so mentions from
 * before they asked aren't sent. they're still listed as unread on the site. */
function mentionNotifySetEmail($userid, $on)
{
	if(TMBO::readonly()) return;
	$userid = (int)$userid;
	$on = $on ? 1 : 0;
	tmbo_query("INSERT INTO offensive_mention_notify (userid, email, last_commentid)
	            SELECT $userid, $on, COALESCE(MAX(commentid), 0) FROM offensive_mentions WHERE userid = $userid
	            ON DUPLICATE KEY UPDATE
	              last_commentid = IF($on AND NOT email, VALUES(last_commentid), last_commentid),
	              email = VALUES(email)");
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

/* the email for a user's unread mentions. $mentions is rows of commentid, fileid,
 * comment, commenter and filename, oldest first; $total counts all of them.
 * returns array(subject, body). */
function mentionEmail($username, $mentions, $total, $userid)
{
	$subject = $total == 1
		? $mentions[0]["commenter"]." mentioned you on [this might be offensive]"
		: "$total new mentions on [this might be offensive]";

	$body = "";
	foreach($mentions as $m) {
		$body .= $m["commenter"]." mentioned you in \"".$m["filename"]."\":\n\n";
		$body .= "  ".mentionExcerpt($m["comment"], 200)."\n";
		$body .= "  ".MENTION_NOTIFY_SITE."/offensive/?c=comments&fileid=".$m["fileid"]."&comment=".$m["commentid"]."#".$m["commentid"]."\n\n\n";
	}
	if($total > count($mentions)) {
		$body .= "...and ".($total - count($mentions))." more. They're all in your unread comments.\n\n";
	}

	$body .= "-- \n";
	$body .= "You get at most one of these a day, and only for mentions you haven't read yet. ";
	$body .= "Change that in your settings:\n".MENTION_NOTIFY_SITE."/offensive/?c=settings\n\n";
	$body .= "Or stop these emails for $username with one click:\n".mentionUnsubscribeLink($userid)."\n";

	return array($subject, $body);
}

/* sends $userid's email. false if mail() refused it. */
function mentionSendEmail($address, $username, $mentions, $total, $userid)
{
	list($subject, $body) = mentionEmail($username, $mentions, $total, $userid);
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

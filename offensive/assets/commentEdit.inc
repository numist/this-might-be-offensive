<?php

/* settings and edit sessions for comment editing. see COMMENT EDITING in
 * DEPLOYING for the admin side.
 *
 * a comment can be opened for editing by its author while it's inside the
 * edit window: comment_edit_window seconds after it was posted or last
 * saved, and no later than comment_edit_max_age seconds after it was posted.
 * opening it starts an edit session, and a save is accepted while either the
 * window or the session is still open, so the window closing while someone
 * types doesn't lose their edit.
 *
 * the settings live in admin/.config. a missing or 0 comment_edit_window
 * turns editing off, which is what makes it safe to deploy before every host
 * that shares the database runs this code.
 *
 * no dependencies beyond the global $config, so admin/ scripts can use it.
 */

// a click on "edit" at 2:59 can reach the server at 3:01
const COMMENT_EDIT_GRACE = 5;
const COMMENT_EDIT_SESSION_DEFAULT = 600;
// no setting may be longer than this
const COMMENT_EDIT_SETTING_MAX = 3600;

function commentEditSetting($key)
{
	global $config;

	if(!is_array($config) || !isset($config[$key]) || !is_numeric($config[$key])) {
		return 0;
	}
	return max(0, min(COMMENT_EDIT_SETTING_MAX, (int)$config[$key]));
}

/* seconds a comment stays open to editing after it was posted or last
 * saved. 0 means editing is off. */
function commentEditWindow()
{
	return commentEditSetting("comment_edit_window");
}

/* seconds after posting when no new edit can start. 0 means no cap. */
function commentEditMaxAge()
{
	return commentEditSetting("comment_edit_max_age");
}

/* seconds an edit, once opened inside the window, can still be saved. */
function commentEditSession()
{
	$session = commentEditSetting("comment_edit_session");
	return $session > 0 ? $session : COMMENT_EDIT_SESSION_DEFAULT;
}

/* seconds left to start an edit, from how long ago the comment was posted
 * ($age) and last saved ($since_last); 0 if it can't be edited. */
function commentEditSecondsLeft($age, $since_last)
{
	$window = commentEditWindow();
	if($window == 0) return 0;

	$left = $window - (int)$since_last;
	$max_age = commentEditMaxAge();
	if($max_age > 0) {
		$left = min($left, $max_age - (int)$age);
	}
	return max(0, $left);
}

/* edit sessions are redis keys, one per comment revision, holding the
 * author's userid. NX: opening the editor again while one exists gets the
 * same session, not a fresh one, so it can't be stretched. */
function commentEditSessionKey($commentid, $revision)
{
	return "commentedit:".(int)$commentid.":".(int)$revision;
}

/* starts a session for $userid, or finds theirs; seconds left in it, or 0
 * when another user holds it or redis is unavailable. */
function commentEditSessionStart($commentid, $revision, $userid)
{
	global $redis;
	if(!$redis) return 0;

	$key = commentEditSessionKey($commentid, $revision);
	try {
		$redis->set($key, (int)$userid, "EX", commentEditSession(), "NX");
		if($redis->get($key) != (int)$userid) return 0;
		return max(0, (int)$redis->ttl($key));
	} catch(Exception $e) {
		trigger_error("comment edit session: ".$e->getMessage(), E_USER_WARNING);
		return 0;
	}
}

/* seconds left in $userid's session, 0 when there isn't one. fails closed:
 * without redis, only saves inside the window go through. */
function commentEditSessionLeft($commentid, $revision, $userid)
{
	global $redis;
	if(!$redis) return 0;

	$key = commentEditSessionKey($commentid, $revision);
	try {
		if($redis->get($key) != (int)$userid) return 0;
		return max(0, (int)$redis->ttl($key));
	} catch(Exception $e) {
		trigger_error("comment edit session: ".$e->getMessage(), E_USER_WARNING);
		return 0;
	}
}

function commentEditSessionEnd($commentid, $revision)
{
	global $redis;
	if(!$redis) return;

	try {
		$redis->del(commentEditSessionKey($commentid, $revision));
	} catch(Exception $e) {
		// it expires on its own
	}
}

?>

<?php

function sqlEscape($string) {

	global $link;
	if(ini_get("magic_quotes_gpc")) {
		$string = str_replace( "\\'", "'", $string );
		$string = str_replace( '\\"', '"', $string );
	}
	return mysqli_real_escape_string($link, $string);
}

function htmlEscape($string) {
	return str_replace(array("<", ">", '"', "'"), 
	                   array("&lt;", "&gt;", "&quot;", "&#39;"),
	                   preg_replace("/&(?!#)/", 
	                                "&amp;", 
	                                $string));
}

/* fetch a secret out of admin/.config, which is not in source control.
 *
 * resolves at the point of use rather than at parse time: core.inc includes
 * activationFunctions.inc before admin/mysqlConnectionInfo.inc, so $config does
 * not exist yet while this function's callers are being parsed.
 *
 * a missing or too-short secret is fatal, and there is deliberately no default.
 */
function tmbo_secret($key) {
	global $config;

	if(!isset($config) || !is_array($config) ||
	   !array_key_exists($key, $config) || strlen($config[$key]) < 32) {
		/* E_USER_ERROR only terminates by way of tmbo_error_handler, which is
		 * installed by header.inc and returns early if error_reporting is lowered.
		 * falling through would return null, which concatenates into a caller's
		 * key as "" -- the default this function promises not to have.
		 */
		trigger_error("missing or too-short secret \"$key\" in admin/.config", E_USER_ERROR);
		exit;
	}

	return $config[$key];
}

/* generate $bytes cryptographically strong random bytes, hex encoded.
 * php 5.5 has no random_bytes(), so the sources are tried in turn by hand.
 * every one is a CSPRNG, and there is deliberately no mt_rand()/uniqid()
 * fallback: callers use this for credentials, so failing outright is correct
 * and predictable output is not.
 */
function tmbo_random_hex($bytes) {
	if(function_exists("openssl_random_pseudo_bytes")) {
		$strong = false;
		$raw = openssl_random_pseudo_bytes($bytes, $strong);
		if($raw !== false && $strong) return bin2hex($raw);
	}

	if(function_exists("mcrypt_create_iv")) {
		$raw = @mcrypt_create_iv($bytes, MCRYPT_DEV_URANDOM);
		if($raw !== false && strlen($raw) == $bytes) return bin2hex($raw);
	}

	$fh = @fopen("/dev/urandom", "rb");
	if($fh !== false) {
		$raw = @fread($fh, $bytes);
		fclose($fh);
		if($raw !== false && strlen($raw) == $bytes) return bin2hex($raw);
	}

	// see tmbo_secret() on why this does not rely on E_USER_ERROR to terminate:
	// returning null here hands the caller an empty credential.
	trigger_error("no source of cryptographic randomness available", E_USER_ERROR);
	exit;
}

/* compare two strings in constant time.
 * php 5.6 has hash_equals() for this; we don't, so it's spelled out here.
 * comparing secrets with == leaks their contents through timing, and php's
 * == will also happily type-juggle two numeric-looking strings into equality.
 */
function tmbo_hash_equals($known, $given) {
	if(!is_string($known) || !is_string($given)) return false;

	$len = strlen($known);
	if($len !== strlen($given)) return false;

	$diff = 0;
	for($i = 0; $i < $len; $i++) {
		$diff |= ord($known[$i]) ^ ord($given[$i]);
	}
	return $diff === 0;
}

/* how users.password is stored.
 *
 * three formats can be in the column:
 *   - 40 hex digits: a bare sha1 of the password. what every account had
 *     before 2026-12; still accepted, never written once PASSWORD_STORE_MODERN
 *     is on.
 *   - "sha1:" then a password_hash() of that sha1: a legacy hash wrapped in
 *     bcrypt by admin/wrapLegacyPasswords.php, so a leaked table doesn't give
 *     away accounts that haven't logged in since.
 *   - a password_hash() of the password itself ("$2y$..." today).
 * a successful password login upgrades the first two to the third
 * (passwordUpgrade()).
 *
 * the sandbox and production share one database (see DEPLOYING), and code from
 * before 2026-12-09 reads only the first format. this was turned on only after
 * every host that serves logins ran code that reads all three: never deploy a
 * host older than that against this database.
 */
const PASSWORD_STORE_MODERN = true;
const PASSWORD_LEGACY_PREFIX = "sha1:";

/* passwords are trimmed everywhere they're set or checked, so stray spaces
 * from autofill or a paste don't matter.
 */
function passwordInput($pw)
{
	return trim((string)$pw);
}

/* the sha1 hashes that count as a match for a typed password: the trimmed one,
 * and the untrimmed one for passwords set before trimming, when only
 * registration trimmed.
 */
function passwordHashes($pw)
{
	$hashes = array(sha1(passwordInput($pw)));
	if((string)$pw !== passwordInput($pw)) {
		$hashes[] = sha1((string)$pw);
	}
	return $hashes;
}

function passwordIsLegacySha1($storedHash)
{
	return is_string($storedHash) && strlen($storedHash) == 40 && ctype_xdigit($storedHash);
}

function passwordIsWrappedSha1($storedHash)
{
	return is_string($storedHash) && strncmp($storedHash, PASSWORD_LEGACY_PREFIX, strlen(PASSWORD_LEGACY_PREFIX)) === 0;
}

/* the value to store in users.password for a new password. */
function passwordHash($pw)
{
	$pw = passwordInput($pw);
	return PASSWORD_STORE_MODERN ? password_hash($pw, PASSWORD_DEFAULT) : sha1($pw);
}

/* a stored bare sha1, wrapped so it no longer cracks offline at sha1 speed. */
function passwordWrapLegacy($sha1)
{
	return PASSWORD_LEGACY_PREFIX.password_hash(strtolower($sha1), PASSWORD_DEFAULT);
}

function passwordMatches($storedHash, $pw)
{
	if(!is_string($storedHash) || $storedHash === "") return false;

	if(passwordIsLegacySha1($storedHash)) {
		$match = false;
		foreach(passwordHashes($pw) as $hash) {
			// no early exit, so timing doesn't say which form matched.
			$match = tmbo_hash_equals(strtolower($storedHash), $hash) || $match;
		}
		return $match;
	}

	if(passwordIsWrappedSha1($storedHash)) {
		$inner = substr($storedHash, strlen(PASSWORD_LEGACY_PREFIX));
		$match = false;
		foreach(passwordHashes($pw) as $hash) {
			$match = password_verify($hash, $inner) || $match;
		}
		return $match;
	}

	return password_verify(passwordInput($pw), $storedHash);
}

/* after a password login, replaces a sha1-based or outdated hash with a
 * current one. only writes if the row still holds the hash that was checked,
 * so a password changed in the meantime isn't overwritten.
 *
 * this changes users.password, which the remember cookie and outstanding
 * reset and email-change links are keyed on, so it invalidates those once.
 * callers issue any new remember cookie after this.
 */
function passwordUpgrade($userid, $storedHash, $pw)
{
	if(!PASSWORD_STORE_MODERN || TMBO::readonly()) return;
	if(!passwordIsLegacySha1($storedHash) && !passwordIsWrappedSha1($storedHash) &&
	   !password_needs_rehash($storedHash, PASSWORD_DEFAULT)) {
		return;
	}
	$userid = (int)$userid;
	$new = sqlEscape(passwordHash($pw));
	$old = sqlEscape($storedHash);
	tmbo_query("UPDATE users SET timestamp = timestamp, password = '$new'
	            WHERE userid = $userid AND password = '$old' LIMIT 1");
}

/* per-session value proving a request was built by one of our own pages.
 *
 * the session cookie answers "who is this", and the browser attaches it to any
 * request to us however that request was provoked -- which is why a form another
 * site submits on a user's behalf arrives authenticated.  this value answers a
 * different question, and nothing attaches it automatically: it has to be written
 * into the request, and a page on another origin cannot read it to do so.
 *
 * minted on demand so anonymous forms can carry one too.  survives
 * session_regenerate_id(), which keeps $_SESSION and changes only the id.
 */
function csrfToken() {
	if(!array_key_exists('csrf', $_SESSION)) {
		$_SESSION['csrf'] = tmbo_random_hex(16);
	}
	return $_SESSION['csrf'];
}

/* does this request carry the token of the session making it?
 * deliberately does not mint one: a session with no token yet cannot have issued
 * the form being submitted.
 */
function csrfValid() {
	return array_key_exists('csrf', $_SESSION) &&
	       array_key_exists('csrf', $_REQUEST) &&
	       tmbo_hash_equals($_SESSION['csrf'], $_REQUEST['csrf']);
}

/* escape a value for XML element content.
 *
 * htmlEscape() is not a substitute.  An XML parser decodes entities in element
 * content, so a value that was html-escaped once arrives at the consumer decoded
 * back to markup; it has to be escaped again to survive that decode inert.  Nor
 * does htmlEscape() touch "&" followed by "#", which a reader will decode too.
 *
 * Content inside <![CDATA[ ]]> is not decoded and does not want this.  It wants its
 * own terminator to be unreachable instead -- check that whatever goes in cannot
 * contain "]]>" before relying on the section.
 */
function xmlEscape($string) {
	return htmlspecialchars($string, ENT_QUOTES | ENT_XML1, "UTF-8");
}

/*
 * sanitizeUploadTitle -- make a user-supplied upload title safe to use as the
 * stored file name, the URL segment and the database value it doubles as.
 *
 * Drops control, bidi-override and zero-width characters (ZWJ is kept so emoji
 * sequences survive), replaces characters that mean something in paths or URLs
 * with "_", collapses whitespace, strips leading dots and trailing dots/spaces,
 * and caps the length in bytes so "{id}_" + title + extension stays under the
 * filesystem's 255-byte name limit and the VARCHAR(255) column.
 *
 * Output still has to go through htmlEscape(); this is not an XSS defense.
 * The extension is not handled here: upload_type() forces it from the file's
 * detected type.
 */
function sanitizeUploadTitle($title, $maxBytes = 180)
{
	$title = mb_scrub((string)$title, "UTF-8");
	$title = preg_replace('/\s+/u', " ", $title);
	$title = preg_replace('/[\p{Cc}\x{200B}\x{200C}\x{200E}\x{200F}\x{202A}-\x{202E}\x{2060}-\x{2069}\x{FEFF}\x{FFFD}]/u', "", $title);
	$title = str_replace(array("/", "\\", "?", "#", "&", "%", '"', "'", "<", ">", ":", "*", "|"), "_", $title);
	$title = rtrim(ltrim($title, " ."), " .");
	if(strlen($title) > $maxBytes) {
		$title = rtrim(mb_strcut($title, 0, $maxBytes, "UTF-8"), " .");
	}
	return $title;
}

function getFileExtension($filename) {
	preg_match( "/\.[^\.]+$/", $filename, $matches );
	if(is_array($matches) && isset($matches[0])) return $matches[0];
	return null;
}

function ensureDirExists( $path ) {
	$basePath = dirname(realpath($_SERVER['SCRIPT_FILENAME']));	
	$curPath = $basePath;
	foreach( explode( '/', $path ) as $dir ) {
		$curPath .= "/$dir";
		if( ! file_exists( $curPath ) ) {
			mkdir( $curPath ) or trigger_error("could not create directory path $curPath from ".getcwd(), E_USER_ERROR);
		}
	}
}

function publishChange($type, $channels, $data) {
	global $redis;
	$payload = json_encode(array(
		'type' => $type,
		'data' => $data
	));
	foreach($channels as $channel) {
	 	$redis->publish($channel, $payload);
	}
}

function box($message, $title="hmm:") {
	?>
	<div class="contentbox">
		<div class="heading"><?= $title ?></div>
		<div class="bluebox">
			<div style="text-align:center">
				<?= $message ?>
			</div>
		</div>
	</div>
	<?php
}

function array_top($arr) {
	return reset($arr);
}

function ssl() {
	return (isset($_SERVER["HTTPS"]) && $_SERVER["HTTPS"] == "on");
}

function id($id) {
	return $id;
}

/*
 * human-readable duration since $timestamp (anything strtotime understands),
 * using the largest whole unit: "6 minutes", "1 hour", "2 years".
 */
function time_ago($timestamp) {
	$d = (new DateTime($timestamp))->diff(new DateTime());
	$parts = array("year" => $d->y, "month" => $d->m, "week" => intdiv($d->d, 7),
	               "day" => $d->d, "hour" => $d->h, "minute" => $d->i);
	foreach($parts as $name => $n) {
		if($n > 0) return $n." ".$name.($n == 1 ? "" : "s");
	}
	return "less than a minute";
}


// the thumbnail views' size, "large" or "small" (the thumbnail_size pref).
// the view links add &size=, which saves the pref, so the choice sticks.
function thumbnailSize()
{
	if(!me()) return "large";
	$size = isset($_GET["size"]) ? $_GET["size"] : null;
	if($size === "small" || $size === "large") {
		if(me()->getPref("thumbnail_size") != $size) {
			me()->setPref("thumbnail_size", $size);
		}
		return $size;
	}
	return me()->getPref("thumbnail_size") == "small" ? "small" : "large";
}

// the data attribute that makes a .grid_thumbs box show smaller thumbnails,
// more to a row. styles/grid.css draws it.
function thumbnailSizeAttr()
{
	return thumbnailSize() == "small" ? ' data-thumbnail-size="small"' : "";
}

// an on/off pref as a switch: a little form that sets it through
// setPref.php, which sends the browser back to the page. the hidden v is
// sent when the switch is off, and the switch's own v, after it, wins when
// it's on. with javascript, flipping the switch saves it (data-autosave,
// tmbolib.js); without, the save button does. $on and $off are the pref's
// values for each state. $label is HTML naming the setting; a <small> at
// its end is a description, which theme.css lines up under the name.
// $attrs is any extra markup for the <input>.
function prefSwitch($pref, $label, $on = "1", $off = "", $attrs = "")
{
	$checked = me()->getPref($pref) == $on;
	ob_start();
?><form action="/offensive/setPref.php" data-autosave><input type="hidden" name="p" value="<?= htmlEscape($pref) ?>"/><input type="hidden" name="v" value="<?= htmlEscape($off) ?>"/><label><input type="checkbox" switch name="v" value="<?= htmlEscape($on) ?>"<?= $checked ? " checked" : "" ?><?= $attrs ?>/> <?= $label ?></label><button>save</button></form><?php
	return ob_get_clean();
}

// the control that favorites $upload for the viewer, or takes it off their
// favorites (?c=favorites): "favorite"/"unfavorite" in link style, like
// subscribe, or with $heart, a heart (outlined, filled once favorited) whose
// word is for screen readers. a form, so it works without JavaScript and
// can't be triggered from another site; offensive/js/favorites.js posts it
// in place. on says what a press does: 1 favorites, 0 unfavorites, and the
// button carries data-favorited while it is one. theme.css draws both.
// a heart and how many users favorited the upload, for a list sorted by
// them, or "" where the upload's query didn't count them. the word is for
// screen readers (theme.css).
function favoriteCount($upload)
{
	$n = $upload->favoriteCount();
	return $n === null ? "" : "<span data-favorites>$n<span> favorite".($n == 1 ? "" : "s")."</span></span>";
}

function favoriteToggle($upload, $heart = false)
{
	$on = $upload->favorited();
	ob_start();
?><form class="favorite" method="post" action="/offensive/favorite.php"<?= $heart ? " data-heart" : "" ?>><input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/><input type="hidden" name="fileid" value="<?= $upload->id() ?>"/><input type="hidden" name="on" value="<?= $on ? "0" : "1" ?>"/><button<?= $heart ? "" : ' class="linkbutton"' ?><?= $on ? " data-favorited" : "" ?> title="<?= $on ? "take this off your favorites" : "add this to your favorites" ?>"><span><?= $on ? "unfavorite" : "favorite" ?></span></button></form><?php
	return ob_get_clean();
}

// the view options menu above a list: a button showing the current view
// and sort, which opens a popover listing the choices as links. it works
// without JavaScript (popovertarget), and styles/grid.css anchors it to
// the button. $listHref and $thumbsHref link to the list and to the
// thumbnails (&size= is added), $view is "list", "large" or "small", or
// null for a list without thumbnails, which gets no view choices.
// $sorts, if any, is key => array(label, href), and $sort is the current
// key. a page has one of these.
function listOptions($listHref, $thumbsHref, $view, $sorts = array(), $sort = null)
{
	$views = array("list" => "list", "large" => "large thumbnails", "small" => "small thumbnails");
	$groups = array();
	$summary = array();
	if($view !== null) {
		$groups["view"] = array();
		foreach($views as $key => $label) {
			$href = $key == "list" ? $listHref : $thumbsHref."&size=".$key;
			$groups["view"][] = array($label, $href, $key == $view);
		}
		$summary[] = $views[$view];
	}
	if(count($sorts) > 0) {
		$groups["sort by"] = array();
		foreach($sorts as $key => $option) {
			$groups["sort by"][] = array($option[0], $option[1], $key === $sort);
			if($key === $sort) {
				$summary[] = $option[0];
			}
		}
	}
	// a sort the menu doesn't offer (an old link's) leaves nothing to show
	if(count($summary) == 0) {
		$summary[] = "view options";
	}
	ob_start();
?>
<div class="listOptions">
	<button type="button" class="linkbutton" popovertarget="listOptions" popovertargetaction="toggle" aria-label="view options: <?= htmlEscape(implode(", ", $summary)) ?>"><?= htmlEscape(implode(" · ", $summary)) ?></button>
	<div id="listOptions" popover>
<?php foreach($groups as $heading => $options) { ?>
		<p id="listOptions-<?= str_replace(" ", "-", $heading) ?>"><?= $heading ?></p>
		<ul aria-labelledby="listOptions-<?= str_replace(" ", "-", $heading) ?>">
<?php	foreach($options as $option) {
		list($label, $href, $current) = $option; ?>
			<li><a href="<?= htmlEscape($href) ?>"<?= $current ? ' aria-current="true"' : "" ?>><?= htmlEscape($label) ?></a></li>
<?php	} ?>
		</ul>
<?php } ?>
	</div>
</div>
<?php
	return ob_get_clean();
}

// the images tab's view options. $page is "main" (the list) or "thumbs",
// and $sort is "date_desc", "commented_desc" or "favorites_desc". each link keeps the rest of
// the query.
function imagesListOptions($page, $sort)
{
	$keep = query_string("c p size", "&");
	return listOptions(
		Link::content("main").$keep,
		Link::content("thumbs").$keep,
		$page == "main" ? "list" : thumbnailSize(),
		array(
			"date_desc" => array("newest", Link::content($page).query_string("c p sort", "&")."&sort=date_desc"),
			"commented_desc" => array("latest comment", Link::content($page).query_string("c p sort", "&")."&sort=commented_desc"),
			"favorites_desc" => array("most favorited", Link::content($page).query_string("c p sort", "&")."&sort=favorites_desc"),
		),
		$sort);
}

// the images tab's sort, shared by its list and thumbnail views: &sort= picks
// one and remembers it in the sortorder_images pref, and without &sort= the
// tab shows the one last picked, so leaving the tab and coming back keeps it.
// a &sort= core_getuploads() doesn't take is returned as is, for it to reject.
function imagesListSort()
{
	$sorts = array("date_desc", "commented_desc", "favorites_desc");
	$sort = isset($_GET["sort"]) && is_string($_GET["sort"]) ? $_GET["sort"] : null;
	if($sort !== null) {
		if(in_array($sort, $sorts, true) && me()->getPref("sortorder_images") != $sort) {
			me()->setPref("sortorder_images", $sort);
		}
		return $sort;
	}
	$sort = me()->getPref("sortorder_images");
	return in_array($sort, $sorts, true) ? $sort : "date_desc";
}

// whether a list of images shows thumbnails. the images tab, the hall of
// fame, the yearbook and a user's contributions share one choice, the index pref: &view=thumbs or
// &view=list picks one and remembers it, and without &view= the list shows
// the one last picked.
function listViewThumbs()
{
	$view = isset($_GET["view"]) ? $_GET["view"] : null;
	if($view === "thumbs" || $view === "list") {
		// the images tab's list view is "" (main.inc), not "main"
		$index = $view === "thumbs" ? "thumbs" : "";
		if(me()->getPref("index") != $index) {
			me()->setPref("index", $index);
		}
		return $view === "thumbs";
	}
	return me()->getPref("index") == "thumbs";
}

// how many consecutive comments without text "collapse votes" collapses
// (the collapse_votes_min pref, set on the settings page). at least 1.
function collapseVotesMin()
{
	$min = me()->getPref("collapse_votes_min");
	return is_intger($min) && $min >= 1 ? (int)$min : 5;
}

// how many comments around it a link to one comment shows, the rest of
// the thread collapsed (the comment_window pref, set on the settings page).
// 0 shows the whole thread, as does turning off the collapse_threads pref.
function commentWindowSize()
{
	if(me()->getPref("collapse_threads") === "0") return 0;
	return commentWindowSetting();
}

// the comment_window pref alone, what the settings page shows next to the
// collapse_threads switch
function commentWindowSetting()
{
	$size = me()->getPref("comment_window");
	return is_intger($size) && $size >= 0 ? (int)$size : 100;
}


/* a warning for browsers too old for the site's CSS. it's always in the page
	and theme.css hides it, so only a browser that can't parse the hiding rule
	sees it. no JS or user agent sniffing. */
function oldBrowserNotice() { ?>
	<p class="oldBrowser">your browser is too old for this site: pages will look broken and some menus won't open. a current Safari, Chrome, Firefox, or any other modern browser fixes it. Ray personally likes Vivaldi. if your computer can't run one, we're sorry, but not sorry enough to stop using new CSS.</p>
<?php }

// the start of a comment, about three lines of the 70ch preview, so a list
// of them stays small: the profile's recent remarks and the subscriptions
// page's latest comments. CSS clamps it to three lines.
function remarkPreview( $text ) {
	$text = trim(preg_replace('/\s+/u', ' ', mb_scrub($text, "UTF-8")));
	return mb_strimwidth($text, 0, 240, "…", "UTF-8");
}

/*
 * the newest comment with text in a thread: its id, time, author and text,
 * the author and text null if the viewer squelched them. votes alone don't
 * count, as with the latest comment sorts (offensive_count_cache.last_comment).
 * walks the thread's comments newest first, so it stops at the first one with
 * text: one short indexed lookup per row of a list.
 */
function latestTextComment($fileid) {
	$fileid = (int)$fileid;
	$result = tmbo_query("SELECT c.id, c.userid, c.timestamp, c.comment, u.username
	                      FROM offensive_comments c JOIN users u ON u.userid = c.userid
	                      WHERE c.fileid = $fileid AND c.comment <> ''
	                      ORDER BY c.id DESC LIMIT 1");
	$row = mysqli_fetch_assoc($result);
	if(!$row) return null;
	if(me() && me()->squelched((int)$row['userid'])) {
		$row['username'] = null;
		$row['comment'] = null;
	}
	return $row;
}

/*
 * "<user> commented <time> ago", linking to the comment, and the start of it
 * (remarkPreview()), for a row of a list or a thumbnail. $comment is
 * latestTextComment()'s, and null draws nothing.
 */
function latestCommentLines($fileid, $comment) {
	if(!$comment) return;
	?>
	<time datetime="<?= $comment['timestamp'] ?>"><?= $comment['username'] === null ? "" : htmlEscape($comment['username'])." " ?><a href="<?= Link::threadComment($fileid, $comment['id']) ?>">commented <?= time_ago($comment['timestamp']) ?> ago</a></time>
	<?php if($comment['comment'] !== null) { ?>
	<blockquote><?= htmlEscape(remarkPreview($comment['comment'])) ?></blockquote>
	<?php }
}

// every occasion in offensive/data/occasions.inc, name => array(first, end).
function occasionList() {
	require("offensive/data/occasions.inc");
	return $occasions;
}

// the occasions running on $day ("mm-dd", default the viewer's today), as
// class names.
function occasions($day = null) {
	if($day === null) $day = occasionToday();
	$on = array();
	foreach(occasionList() as $name => $range) {
		list($first, $end) = $range;
		$running = $first <= $end
			? $day >= $first && $day < $end
			: $day >= $first || $day < $end;
		if($running) $on[] = $name;
	}
	return $on;
}

// the occasions this page wears, as class names: today's, unless the viewer
// turned them off. an admin can preview any occasion on any day for the
// rest of the session: ?occasion=<name> starts it, ?occasion=none shows no
// occasion even one that is running, and ?occasion= (empty) goes back to
// the calendar.
function pageOccasions() {
	static $on = null;
	if($on !== null) return $on;
	if(me() && me()->status() == "admin") {
		if(isset($_GET['occasion'])) {
			$preview = $_GET['occasion'];
			if($preview === "") {
				unset($_SESSION['occasion_preview']);
			} else if($preview === "none" || array_key_exists($preview, occasionList())) {
				$_SESSION['occasion_preview'] = $preview;
			} else {
				trigger_error("no occasion named \"".htmlEscape($preview)."\"", E_USER_WARNING);
			}
		}
		$preview = occasionPreview();
		if($preview !== null) {
			return $on = $preview === "none" ? array() : array($preview);
		}
	}
	if(me() && me()->getPref("occasions") == "0") return $on = array();
	return $on = occasions();
}

// today as "mm-dd" in the viewer's time zone, which occasionClock() keeps in
// the tz cookie, so occasions start and end at the viewer's midnight. until
// the browser has set it (the first page a browser sees), the server's zone.
function occasionToday() {
	$zone = isset($_COOKIE['tz']) && is_string($_COOKIE['tz'])
		&& in_array($_COOKIE['tz'], timezone_identifiers_list(), true)
		? new DateTimeZone($_COOKIE['tz'])
		: null;
	return (new DateTime("now", $zone))->format("m-d");
}

// a script for the page's <head> that keeps the tz cookie in step with the
// browser's time zone, for occasionToday().
function occasionClock() {
	return '<script>(() => {
		const tz = Intl.DateTimeFormat().resolvedOptions().timeZone;
		if(tz && !document.cookie.split("; ").includes("tz=" + encodeURIComponent(tz))) {
			document.cookie = "tz=" + encodeURIComponent(tz) + "; path=/; max-age=31536000; samesite=lax; secure";
		}
	})();</script>';
}

// the occasion an admin is previewing ("none" for none at all), or null
// when the calendar decides. pageOccasions() sets it.
function occasionPreview() {
	return isset($_SESSION['occasion_preview']) ? $_SESSION['occasion_preview'] : null;
}

// an occasion's days for people, e.g. "dec 23 to dec 25" or "mar 17".
function occasionDays($range) {
	list($first, $end) = $range;
	list($m, $d) = explode("-", $first);
	$from = strtolower(date("M j", mktime(0, 0, 0, (int)$m, (int)$d, 2001)));
	list($m, $d) = explode("-", $end);
	$to = strtolower(date("M j", mktime(0, 0, 0, (int)$m, (int)$d - 1, 2001)));
	return $from == $to ? $from : "$from to $to";
}

// queue the stylesheets of the page's occasions (offensive/occasions/
// <name>.css), after every other stylesheet so their colors win.
function occasionStyles() {
	foreach(pageOccasions() as $name) {
		occasionAsset("CSS", "/offensive/occasions/$name.css");
	}
}

// queue the scripts of the page's occasions (offensive/occasions/<name>.js).
function occasionScripts() {
	foreach(pageOccasions() as $name) {
		occasionAsset("JS", "/offensive/occasions/$name.js");
	}
}

function occasionAsset($manager, $file) {
	if(file_exists(get_include_path().$file)) {
		$manager::add($file);
	}
}

// attributes for the page's <html>: the page's occasions as classes, and
// from the viewer's preferences, link previews off on hover (theme.css) and
// which kinds of upload the viewer filters out, for thumbImg()'s thumbnails.
function rootAttrs() {
	$attrs = "";
	$classes = pageOccasions();
	if($classes) {
		$attrs .= ' class="'.implode(" ", $classes).'"';
	}
	if(!me()) return $attrs;
	if(me()->getPref("hover_link_previews") == 0) {
		$attrs .= ' data-hover-previews="off"';
	}
	$hide = array();
	foreach(array("nsfw", "tmbo", "bad") as $filter) {
		if(me()->getPref("hide_".$filter) == 1) $hide[] = $filter;
	}
	if($hide) {
		$attrs .= ' data-hide="'.implode(" ", $hide).'"';
	}
	return $attrs;
}

// an upload's thumbnail, or a placeholder for it when the viewer may not
// want to see it. an nsfw, tmbo or bad upload's img shows the placeholder
// and keeps the real thumbnail in --thumb, and theme.css shows that unless
// the viewer filters it out (rootAttrs()), or while the pointer is over its
// link or the link has keyboard focus. the real thumbnail isn't fetched
// until it shows. the kinds are the upload's own, so the markup is the same
// for every viewer and realtime can send one copy to everyone. a squelched
// uploader's thumbnail is always a placeholder until hovered. $attrs is
// any other attributes, already escaped, with a leading space, and $style
// any inline style (the img's style attribute also carries --thumb).
function thumbImg($upload, $src, $attrs = "", $style = "") {
	$filters = array();
	if($upload->is_nsfw()) $filters[] = "nsfw";
	if($upload->is_tmbo()) $filters[] = "tmbo";
	if($upload->is_bad()) $filters[] = "bad";
	if($upload->squelched()) $filters[] = "squelched";
	if(!$filters) {
		return '<img src="'.htmlEscape($src).'"'
		      .($style ? ' style="'.htmlEscape($style).'"' : "").$attrs.'>';
	}
	$style = '--thumb: url("'.addcslashes($src, "\\\"\n").'");'.($style ? " $style" : "");
	return '<img src="/offensive/graphics/th-filtered.gif"'
	      .' data-filter="'.implode(" ", $filters).'"'
	      .' style="'.htmlEscape($style).'"'.$attrs.'>';
}
?>

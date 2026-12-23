<?php
	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");

	require_once("offensive/assets/emailChange.inc");

	require("offensive/data/keynav.inc");
	require_once("offensive/assets/keyPrefs.inc");

	require_once("offensive/assets/passwordChange.inc");

	require_once("offensive/assets/mentionNotify.inc");

	function start()
	{
		global $key_options;
		mustLogIn();

		// both steps of an email change redirect back here, so a reload doesn't
		// resubmit and the code doesn't linger in the address bar.
		$result = null;
		if(array_key_exists("emailcode", $_GET)) {
			$result = emailChangeConfirm($_GET['emailcode'],
			                             array_key_exists("newemail", $_GET) ? $_GET['newemail'] : "");
		} else if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("change_email", $_POST)) {
			// an authenticated request is not the same as a request we asked for.
			if(!csrfValid()) {
				trigger_error("rejected an email change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			$result = emailChangeRequest($_POST['change_email'],
			                             array_key_exists("password", $_POST) ? $_POST['password'] : "");
		}
		if($result) {
			$_SESSION['email_change_result'] = $result->message;
			header("Location: ".Link::content("settings"));
			exit;
		}

		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("mention_notify", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a mention notification change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			mentionNotifySetChoices(me()->id(), !empty($_POST['mention_email']),
			                        !empty($_POST['unread_email']), !empty($_POST['topic_email']));
			header("Location: ".Link::content("settings")."#mentions");
			exit;
		}

		// a POST with the token, not prefSwitch()'s setPref.php GET, since
		// another site could make a GET (see setPref.php)
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("favorites_privacy", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a favorites privacy change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			me()->setPref("favorites_public", empty($_POST['favorites_public']) ? "" : "1");
			header("Location: ".Link::content("settings")."#favorites");
			exit;
		}

		// "collapse votes" and how long a run it takes are two prefs, set by
		// one form: the switch and the number in its label.  the switch isn't
		// named collapse_votes, which the thread's own toggle uses (theme.css,
		// tmbolib.js).
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("collapse_votes_min", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a collapse votes change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			me()->setPref("collapse_votes", empty($_POST['collapse_votes_on']) ? "0" : "1");
			if(is_intger($_POST['collapse_votes_min']) && $_POST['collapse_votes_min'] >= 1) {
				me()->setPref("collapse_votes_min", (int)$_POST['collapse_votes_min']);
			}
			header("Location: ".Link::content("settings")."#votes");
			exit;
		}

		// "collapse long threads" and how many comments it keeps are two prefs,
		// set by one form like collapse votes
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("comment_window", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a long thread change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			me()->setPref("collapse_threads", empty($_POST['collapse_threads']) ? "0" : "1");
			if(is_intger($_POST['comment_window']) && $_POST['comment_window'] >= 1) {
				me()->setPref("comment_window", (int)$_POST['comment_window']);
			}
			header("Location: ".Link::content("settings")."#threads");
			exit;
		}

		// the image list's view and thumbnail size are two prefs, set by one
		// set of radios
		$imageLists = array(
			"text" => array("", null),
			"large" => array("thumbs", "large"),
			"small" => array("thumbs", "small"));
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("image_list", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected an image list change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			if(array_key_exists($_POST['image_list'], $imageLists)) {
				list($index, $size) = $imageLists[$_POST['image_list']];
				me()->setPref("index", $index);
				// text keeps the thumbnail size for the next time thumbnails are picked
				if($size !== null) me()->setPref("thumbnail_size", $size);
			}
			header("Location: ".Link::content("settings"));
			exit;
		}
		
		// key bindings. reset posts the rows too, but ignores them, so every
		// binding goes back to its default.
		$reset = array_key_exists("reset", $_POST);
		if(array_key_exists("submit", $_POST) || $reset) {
			$choices = array();
			for($n = 0; !$reset && array_key_exists("key$n", $_POST) && array_key_exists("keycode$n", $_POST); $n++) {
				// filter out invalid options
				if($_POST["key$n"] == "noselect" || !array_key_exists($_POST["key$n"], $key_options)) {
					continue;
				}
				
				if(!array_key_exists($_POST["key$n"], $choices))
					$choices[$_POST["key$n"]] = array();
				$choices[$_POST["key$n"]][] = (int)$_POST["keycode$n"];
			}
		
			$prefnames = array_keys($key_options);
			if(count($choices) > 0) {
				foreach($prefnames as $prefname) {
					if($prefname == "noselect") continue;
					
					if(array_key_exists($prefname, $choices)) {
						me()->setPref($prefname, keyPrefEncode($choices[$prefname]));
					} else {
						me()->setPref($prefname, "");
					}
				}
			} else {
				foreach($prefnames as $prefname) {
					if($prefname == "noselect") continue;
					
					me()->setPref($prefname, "");
				}
			}
		}
		
		// the form names a token by a hash of its id, so no page carries the
		// credential itself.
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("revoke", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a token revoke with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			foreach(core_gettokens() as $token) {
				if(is_string($_POST['revoke']) && hash_equals(tokenHandle($token), $_POST['revoke'])) {
					core_destroytoken($token);
				}
			}
			header("Location: ".Link::content("settings")."#tokens");
			exit;
		}

		// redirect after the change so a reload doesn't resubmit the passwords.
		if($_SERVER['REQUEST_METHOD'] == "POST" && array_key_exists("new_password", $_POST)) {
			if(!csrfValid()) {
				trigger_error("rejected a password change with a missing or wrong csrf token", E_USER_ERROR);
				exit;
			}
			$result = passwordChange(array_key_exists("password", $_POST) ? $_POST['password'] : "",
			                         $_POST['new_password'],
			                         array_key_exists("new_password2", $_POST) ? $_POST['new_password2'] : "");
			$_SESSION['password_change_result'] = $result->message;
			header("Location: ".Link::content("settings")."#password");
			exit;
		}
	}

	function head()
	{
		JS::add("/offensive/js/settings.js");
	}

	function body()
	{
		global $key_options, $key_defaults; ?>

<div class="contentbox">
	<div class="heading">
			set things up how you like 'em.
	</div>
	<?php
		global $activeTab;
		tabs();
	?>
	<div id="prefs" class="bluebox">
		<?php
			// the view the images tab opens in, which is whichever was used last
			$imageList = me()->getPref("index") != "thumbs" ? "text"
			           : (me()->getPref("thumbnail_size") == "small" ? "small" : "large");
		?>
		<form action="<?= Link::content("settings") ?>" method="POST" data-autosave>
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<div role="radiogroup" aria-labelledby="image_list_name">
				<span id="image_list_name">image listings</span>
				<label><input type="radio" name="image_list" value="text"<?= $imageList == "text" ? " checked" : "" ?>/> text</label>
				<label><input type="radio" name="image_list" value="small"<?= $imageList == "small" ? " checked" : "" ?>/> smaller thumbnails</label>
				<label><input type="radio" name="image_list" value="large"<?= $imageList == "large" ? " checked" : "" ?>/> bigger thumbnails</label>
			</div>
			<input type="submit" value="save"/>
		</form>
		<div><?= prefSwitch("hide_nsfw", "nsfw filter <small>hide images tagged not safe for work.</small>") ?></div>
		<div><?= prefSwitch("hide_tmbo", "tmbo filter <small>hide images tagged as maybe offensive.</small>") ?></div>
		<div><?= prefSwitch("hide_bad", "bad filter <small>hide images your fellow maxxers hate: more than 10 [this is bad] votes, and over 9 for every [this is good].</small>") ?></div>
		<div><?= prefSwitch("hover_link_previews", "hover previews <small>show link previews on hover.</small>", "1", "0") ?></div>
		<div><?= prefSwitch("occasions", "seasonal flourishes <small>decorate the site for christmas and other occasions.</small>", "1", "0") ?></div>
		<form id="votes" action="<?= Link::content("settings") ?>" method="POST" data-autosave>
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<label><input type="checkbox" switch name="collapse_votes_on" value="1"<?= me()->getPref("collapse_votes") == 1 ? " checked" : "" ?>/> <span>collapse <input type="number" name="collapse_votes_min" min="1" value="<?= collapseVotesMin() ?>" style="width:4em" aria-label="minimum run length"/> or more consecutive vote-only comments</span></label>
			<input type="submit" value="save"/>
		</form>
		<?php
			// a threshold of 0 (the old "always show the whole thread") reads as off
			$commentWindow = commentWindowSetting();
		?>
		<form id="threads" action="<?= Link::content("settings") ?>" method="POST" data-autosave>
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<label><input type="checkbox" switch name="collapse_threads" value="1"<?= commentWindowSize() > 0 ? " checked" : "" ?>/> <span>collapse long threads to <input type="number" name="comment_window" min="1" value="<?= $commentWindow > 0 ? $commentWindow : 100 ?>" style="width:5em" aria-label="comments to show"/> comments</span> <small>a link to a comment shows that many around it, half before and half after. other thread links show the first half and the last half. the rest are collapsed with links to load more.</small></label>
			<input type="submit" value="save"/>
		</form>
		<form id="favorites" action="<?= Link::content("settings") ?>" method="POST" data-autosave>
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<input type="hidden" name="favorites_privacy" value="1"/>
			<label><input type="checkbox" switch name="favorites_public" value="1"<?= me()->getPref("favorites_public") == "1" ? " checked" : "" ?>/> public favorites <small>let other maxxers see <a href="<?= Link::content("favorites") ?>">your favorites</a>.</small></label>
			<input type="submit" value="save"/>
		</form>
		<?php
			// notification emails need somewhere to go
			if(isValidEmailFormat(me()->email())) {
				$mentionNotify = mentionNotifySettings(me()->id());
		?>
		<form id="mentions" action="<?= Link::content("settings") ?>" method="POST" data-autosave>
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<input type="hidden" name="mention_notify" value="1"/>
			<label><input type="checkbox" switch name="mention_email" value="1"<?= $mentionNotify['email'] ? " checked" : "" ?>/> email me when i’m mentioned <small>only for mentions you haven't read here yet.</small></label>
			<label><input type="checkbox" switch name="unread_email" value="1"<?= $mentionNotify['unread'] ? " checked" : "" ?>/> email me about unread comments <small>new comments in threads you're subscribed to that you haven't read here yet.</small></label>
			<label><input type="checkbox" switch name="topic_email" value="1"<?= $mentionNotify['topics'] ? " checked" : "" ?>/> email me about new discussions <small>topics other maxxers start.</small></label>
			<p><small>whichever you pick come together, in at most one email a day, with a count of new uploads and comments since your last visit.</small></p>
			<input type="submit" value="save"/>
		</form>
		<?php } ?>
	</div>

	<div class="heading">account:</div>
	<div class="bluebox">
		<?php
			$emailResult = null;
			if(array_key_exists("email_change_result", $_SESSION)) {
				$emailResult = $_SESSION['email_change_result'];
				unset($_SESSION['email_change_result']);
			}
			$email = me()->email();
		?>
		<form class="fieldform" method="post" action="<?= Link::content("settings") ?>">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<label for="current_email">email:</label>
			<input type="checkbox" id="change_email_open" name="change_email_open" aria-label="change your email address"<?= $email && !$emailResult ? "" : " checked" ?>/>
			<span><output id="current_email"><?= $email ? htmlEscape($email) : "none" ?></output> <label for="change_email_open">change</label></span>
			<?php if($emailResult) { ?>
				<p role="status"><?= htmlEscape($emailResult) ?></p>
			<?php } ?>
			<p>we’ll send a link to the new address and a notification to the old one.</p>
			<label for="change_email">new address:</label>
			<input type="email" id="change_email" name="change_email" maxlength="60" autocomplete="email" required/>
			<label for="change_email_password">your password:</label>
			<input type="password" id="change_email_password" name="password" autocomplete="current-password" required/>
			<span><label for="change_email_open">cancel</label> <input type="submit" value="send confirmation"/></span>
		</form>
		<?php
			$passwordResult = null;
			if(array_key_exists("password_change_result", $_SESSION)) {
				$passwordResult = $_SESSION['password_change_result'];
				unset($_SESSION['password_change_result']);
			}
		?>
		<form id="password" class="fieldform" method="post" action="<?= Link::content("settings") ?>">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<input type="checkbox" id="change_password_open" name="change_password_open" aria-label="change password"<?= $passwordResult ? " checked" : "" ?>/>
			<span><label for="change_password_open">change password</label></span>
			<?php if($passwordResult) { ?>
				<p role="status"><?= htmlEscape($passwordResult) ?></p>
			<?php } ?>
			<label for="current_password">current password:</label>
			<input type="password" id="current_password" name="password" autocomplete="current-password" required/>
			<label for="new_password">new password:</label>
			<input type="password" id="new_password" name="new_password" minlength="<?= PASSWORD_MIN_LENGTH ?>" autocomplete="new-password" aria-describedby="new_password_rule" required/>
			<label for="new_password2">new password again:</label>
			<input type="password" id="new_password2" name="new_password2" minlength="<?= PASSWORD_MIN_LENGTH ?>" autocomplete="new-password" aria-describedby="new_password_rule" required/>
			<?php if(!$passwordResult || !isPasswordRuleError($passwordResult)) { ?>
				<small id="new_password_rule"><?= htmlEscape(passwordRequirement()) ?></small>
			<?php } ?>
			<span><label for="change_password_open">cancel</label> <input type="submit" value="change password"/></span>
		</form>
	</div>

	<div class="heading">keyboard navigation:</div>
	<div class="bluebox">
		<div id="keynav">
			<form id="keynav_form" action="<?= Link::content("settings") ?>" method="post">
				<!-- one row per binding. settings.js renumbers the field names on submit. -->
				<template id="keynav_row"><?php emitRow("noselect", null, null); ?></template>
				<div id="keynav_rows">
					<?php
					// has the user customized their key layout?
					$custom = false;
					$n = 0;

					$prefnames = array_keys($key_options);
					foreach($prefnames as $prefname) {
						if($prefname == "noselect") continue;
						$values = keyPrefGet(me(), $prefname);
						if($values !== null) {
							foreach($values as $value) {
								emitRow($prefname, $value, $n++);
								$custom = true;
							}
						}
					}
					if(!$custom) {
						foreach($key_defaults as $type => $codes) {
							foreach($codes as $code) {
								emitRow($type, $code, $n++);
							}
						}
					}
					?>
				</div>
				<center>
					<div id="key_add">
						<button type="button" class="linkbutton">add row</button>
					</div>
					<input id="keynav_submit" type="submit" value="Save" name="submit">
					<p><button type="submit" name="reset" value="1" class="linkbutton">reset to defaults</button></p>
				</center>
			</form>
		</div>
	</div>

	<div class="heading">tokens:</div>
	<div class="bluebox">
		<p>these let feed readers, live updates and apps act as you without your password. revoke any you don't recognize.</p>
		<?php
			$tokens = core_gettokens();
			usort($tokens, function($a, $b) {
				return tokenOrder($a) <=> tokenOrder($b) ?: strcmp($b->last_used(), $a->last_used());
			});
		?>
		<ul id="tokens">
			<?php foreach($tokens as $token) {
				list($name, $note) = tokenDescription($token);
				$used = $token->last_used();
				$facts = array("issued ".time_ago($token->issue_date())." ago");
				// the realtime service never records its use
				if($token->issued_to() != "realtime") {
					$facts[] = strtotime($used) > 0 ? "last used ".time_ago($used)." ago" : "never used";
				}
				// the id logs in as you, so only its end shows
				$masked = "****".substr($token->tokenid(), -6);
			?>
			<li>
				<strong><?= htmlEscape($name) ?></strong>
				<small><code><?= htmlEscape($masked) ?></code><br/><span><?= implode("</span> · <span>", array_map("htmlEscape", $facts)) ?></span><?= $note ? "<br/>".htmlEscape($note) : "" ?></small>
				<form action="<?= Link::content("settings") ?>" method="POST">
					<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
					<button name="revoke" value="<?= tokenHandle($token) ?>">revoke</button>
				</form>
			</li>
			<?php } ?>
		</ul>
		<?php if(count($tokens) == 0) { ?>
			<p>no tokens.</p>
		<?php } ?>
	</div>

	<?php
		// admins can try any occasion on any day (pageOccasions())
		if(me()->status() == "admin") {
			$preview = occasionPreview();
			$running = occasions();
			$here = Link::content("settings")."&amp;occasion=";
	?>
	<div class="heading">occasions:</div>
	<div class="bluebox">
		<p>only admins see this. a preview shows on every page for the rest of your session, whatever the date or your seasonal flourishes setting.</p>
		<ul id="occasions">
			<?php foreach(occasionList() as $name => $range) {
				$facts = array(occasionDays($range));
				if(in_array($name, $running)) $facts[] = "running today";
				if($preview === $name) $facts[] = "previewing";
			?>
			<li>
				<strong><?= htmlEscape($name) ?></strong>
				<small><span><?= implode("</span> · <span>", array_map("htmlEscape", $facts)) ?></span></small>
				<?php if($preview !== $name) { ?>
				<a href="<?= $here.rawurlencode($name) ?>">preview</a>
				<?php } ?>
			</li>
			<?php } ?>
		</ul>
		<?php
			$links = array();
			if($preview !== "none") $links[] = '<a href="'.$here.'none">preview no occasion</a>';
			if($preview !== null) $links[] = '<a href="'.$here.'">stop previewing</a>';
		?>
		<p><?= implode(" · ", $links) ?></p>
	</div>
	<?php } ?>

</div>
<?php
	}
	
	// what the tokens list calls a token, and a note on what revoking it does.
	// the site's own tokens are named with a leading space (or "realtime"),
	// apps by their user agent.
	function tokenDescription($token) {
		$to = $token->issued_to();
		if($to == " rss") return array("RSS feeds (read only)", "revoking it changes your feed links, so feed readers need the new ones.");
		if($to == "realtime") return array("live updates", "renews itself: revoking it makes a new one on your next page load.");
		if($to == " tmbo") return array("old site token", "the site no longer uses this.");
		if($to == " (no name)" || trim($to) == "") return array("an app with no name", "");
		return array(strlen($to) > 64 ? substr($to, 0, 61)."…" : $to, "");
	}

	// the site's own tokens first, then apps
	function tokenOrder($token) {
		$order = array(" rss" => 0, "realtime" => 1, " tmbo" => 2);
		$to = $token->issued_to();
		return array_key_exists($to, $order) ? $order[$to] : 3;
	}

	// names a token in the revoke form without the id, which logs in as you
	function tokenHandle($token) {
		return hash("sha256", $token->tokenid());
	}

	// $n numbers the field names so the form saves without JS too. the row
	// template passes null for both.
	function emitRow($prefname, $keycode, $n) {
		global $key_options;?>
		<div>
			<label>
				<span>action</span>
				<select<?= $n === null ? "" : " name=\"key$n\"" ?>>
					<?php foreach($key_options as $name => $desc) {
						?><option value="<?= $name ?>"<?= $name == $prefname ? " selected" : "" ?>><?= $desc ?></option><?php
					} ?>
				</select>
			</label>
			<label>
				<span>key</span>
				<input class="keycode" placeholder="press a key"<?= $n === null ? "" : " name=\"ascii$n\"" ?> value="<?= $keycode === null ? "" : (int)$keycode ?>" />
			</label>
			<button type="button" class="key_delete linkbutton" aria-label="delete row" title="delete row">&times;</button>
			<input type="hidden" class="registered_key"<?= $n === null ? "" : " name=\"keycode$n\"" ?> value="<?= $keycode === null ? "" : (int)$keycode ?>" />
		</div>
	<?php }
?>
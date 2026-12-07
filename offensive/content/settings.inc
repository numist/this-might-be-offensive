<?php
	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");

	require_once("offensive/assets/emailChange.inc");

	require("offensive/data/keynav.inc");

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
			mentionNotifySetEmail(me()->id(), !empty($_POST['mention_email']));
			header("Location: ".Link::content("settings")."#mentions");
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
		
		if(array_key_exists("submit", $_POST)) {
			// check for post for keys
			$choices = array();
			for($n = 0; array_key_exists("key$n", $_POST) && array_key_exists("keycode$n", $_POST); $n++) {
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
						me()->setPref($prefname, serialize($choices[$prefname]));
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
		
		if(array_key_exists("revoke", $_REQUEST)) {
			core_destroytoken($_REQUEST["revoke"]);
			header("Location: ".Link::content("settings"));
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
	<div class="heading">browsing filters:</div>
	<div class="bluebox">
		<p>use the nsfw and tmbo filters to block images that are not safe for work or potentially offensive.  <br />use the bad filter if you trust the judgement of your fellow maxxers.  10 [this is bad] votes and a ratio of 9 bad for every [this is good] causes the bad filter to activate.</p>
		<div style="text-align:center">
			<span><?php
				if(me()->getPref("hide_nsfw") == 1) { ?>
					<a href="<?= Link::setPref("hide_nsfw", "") ?>">turn nsfw filter off</a>
				<?php } else { ?>
					<a href="<?= Link::setPref("hide_nsfw", 1) ?>">turn nsfw filter on</a>
				<?php } ?>
			</span>
						
			<span style="margin-left:48px;"><?php
				if(me()->getPref("hide_tmbo") == 1) { ?>
					<a href="<?= Link::setPref("hide_tmbo", "") ?>">turn tmbo filter off</a>
				<?php } else { ?>
					<a href="<?= Link::setPref("hide_tmbo", 1) ?>">turn tmbo filter on</a>
				<?php } ?>
			</span>
			
			<span style="margin-left:48px;"><?php
				if(me()->getPref("hide_bad") == 1) { ?>
					<a href="<?= Link::setPref("hide_bad", "") ?>">turn bad filter off</a>
				<?php } else { ?>
					<a href="<?= Link::setPref("hide_bad", 1) ?>">turn bad filter on</a>
				<?php } ?>
			</span>
		</div>
	</div>

	<div class="heading">link previews:</div>
	<div class="bluebox">
		<?php
			$hoverPreviewText = me()->getPref("hover_link_previews") == 1
				? "hate link previews on hover? turn that shit off. previews are still available via click on the &#x25A3; before the link."
				: "want link previews on hover? enable that shit.";
		?>
		<p><?= $hoverPreviewText ?></p>
		<div style="text-align:center"><?php
			if(me()->getPref("hover_link_previews") == 1) { ?>
				<a href="<?= Link::setPref("hover_link_previews", 0) ?>">turn hover previews off</a>
			<?php } else { ?>
				<a href="<?= Link::setPref("hover_link_previews", 1) ?>">turn hover previews on</a>
			<?php } ?>
		</div>
	</div>

	<div class="heading">image list:</div>
	<div class="bluebox">
		<?php
			// the view the images tab opens in, which is whichever was used last
			$imageList = me()->getPref("index") != "thumbs" ? "text"
			           : (me()->getPref("thumbnail_size") == "small" ? "small" : "large");
		?>
		<form action="<?= Link::content("settings") ?>" method="POST" style="display:flex;flex-direction:column;align-items:start;gap:var(--spacing-sm)">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<label><input type="radio" name="image_list" value="text"<?= $imageList == "text" ? " checked" : "" ?>/> text</label>
			<label><input type="radio" name="image_list" value="large"<?= $imageList == "large" ? " checked" : "" ?>/> bigger thumbnails</label>
			<label><input type="radio" name="image_list" value="small"<?= $imageList == "small" ? " checked" : "" ?>/> smaller thumbnails</label>
			<input type="submit" value="save"/>
		</form>
	</div>

	<div class="heading">votes in threads:</div>
	<div class="bluebox">
		<p>comments that are only a vote pile up. collapse runs of them into one row of totals with the "collapse votes" link at the top of a thread, or here.</p>
		<form style="text-align:center" action="/offensive/setPref.php">
			<input type="hidden" name="p" value="collapse_votes_min"/>
			<label>collapse <input type="number" name="v" min="1" value="<?= collapseVotesMin() ?>" style="width:4em" aria-label="minimum run length"/> or more consecutive vote-only comments</label>
			<input type="submit" value="save"/>
		</form>
		<div style="text-align:center"><?php
			if(me()->getPref("collapse_votes") == 1) { ?>
				<a href="<?= Link::setPref("collapse_votes", 0) ?>">turn collapsing off</a>
			<?php } else { ?>
				<a href="<?= Link::setPref("collapse_votes", 1) ?>">turn collapsing on</a>
			<?php } ?>
		</div>
	</div>

	<div class="heading">long threads:</div>
	<div class="bluebox">
		<p>a link to a comment opens the thread a little before it, with the earlier comments collapsed and links to load more of them. any other link to a long thread shows that many from its start and end, half each, with the rest collapsed between them.</p>
		<form style="text-align:center" action="/offensive/setPref.php">
			<input type="hidden" name="p" value="comment_window"/>
			<label>show <input type="number" name="v" min="0" value="<?= commentWindowSize() ?>" style="width:5em" aria-label="earlier comments to show"/> comments before the linked one (0 always shows the whole thread)</label>
			<input type="submit" value="save"/>
		</form>
	</div>

	<div class="heading" id="mentions">mention notifications:</div>
	<div class="bluebox">
		<?php
			$mentionNotify = mentionNotifySettings(me()->id());
			$canEmail = isValidEmailFormat(me()->email());
		?>
		<p>hear about @mentions while you're away. at most once a day, and only for mentions you haven't read here yet.</p>
		<form action="<?= Link::content("settings") ?>" method="POST" style="display:flex;flex-direction:column;align-items:start;gap:var(--spacing-sm)">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<input type="hidden" name="mention_notify" value="1"/>
			<label><input type="checkbox" name="mention_email" value="1"<?= $mentionNotify['email'] ? " checked" : "" ?><?= $canEmail ? "" : " disabled" ?>/> email me<?= $canEmail ? " at ".htmlEscape(me()->email()) : " (add an email address below first)" ?></label>
			<input type="submit" value="save"/>
		</form>
	</div>

	<div class="heading">email address:</div>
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
			<p>we’ll send a link to the new address and a notification to the old one.</p>
			<?php if($emailResult) { ?>
				<p role="status"><?= htmlEscape($emailResult) ?></p>
			<?php } ?>
			<label for="current_email">current address:</label>
			<output id="current_email"><?= $email ? htmlEscape($email) : "none" ?></output>
			<label for="change_email">new address:</label>
			<input type="email" id="change_email" name="change_email" maxlength="60" autocomplete="email" required/>
			<label for="change_email_password">your password:</label>
			<input type="password" id="change_email_password" name="password" autocomplete="current-password" required/>
			<input type="submit" value="send confirmation"/>
		</form>
	</div>

	<div class="heading">keyboard navigation:</div>
	<div class="bluebox">
		<div id="keynav">
			<form id="keynav_form" action="<?= Link::content("settings") ?>" method="post">
				<p>choose your own special keyboard nav settings. pick an action from the dropdown, choose a key to make it happen. </p><p>if you see a number in the box instead of a letter, the number is the keycode for the pressed key, which sometimes varies based on keyboard layout.</p><p>if the box has a letter, but the letter is wrong, please let someone know.</p><p>if you try to use the same key for multiple things, I can't help you.  it probably won't work correctly, so don't bother.</p>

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
						$values = me()->getPref($prefname);

						// possible false values here are false or "", so not checking types.
						if($values != false) {
							$values = unserialize($values);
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
					<p>to reset to default, delete all rows and set the last one to "<?= $key_options["noselect"] ?>".</p>
				</center>
			</form>
		</div>
	</div>

	<div class="heading">tokens:</div>
	<div class="bluebox">
		<p>RSS feeds, the web site, and external applications use tokens to log in as you. Here you can see all of your tokens, when they were issued, for whom they were issued, and when they were last used. You can also revoke them here.</p>

			<div align="center" style="padding:1em;">
			<?php
				$tokens = core_gettokens();
				foreach($tokens as $token) {
			?>
			<table>
				<tr>
					<td colspan="2">application: <?= htmlEscape((strlen($token->issued_to()) > 64) ? substr($token->issued_to(), 0, 61)."…" : $token->issued_to()) ?></td>
				</tr>
				<tr>
					<td colspan="2">token: <?= $token->tokenid() ?><?= $token->readonly() ? " (read only)" : "" ?></td>
				</tr>
				<tr>
					<td>issued date: <?= $token->issue_date() ?></td>
					<td>last used: <?= $token->last_used() ?></td>
				</tr>
				<tr>
					<td colspan="2" style="text-align: center;"><a href="<?= $_SERVER["REQUEST_URI"] ?>&revoke=<?= $token->tokenid() ?>">revoke this token</a></td>
				</tr>
			</table>
			<?php } ?>
			</div>
	</div>

	<div class="heading" id="password">password:</div>
	<div class="bluebox">
		<?php
			$passwordResult = null;
			if(array_key_exists("password_change_result", $_SESSION)) {
				$passwordResult = $_SESSION['password_change_result'];
				unset($_SESSION['password_change_result']);
			}
		?>
		<form class="fieldform" method="post" action="<?= Link::content("settings") ?>">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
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
			<input type="submit" value="change password"/>
		</form>
	</div>
</div>
<?php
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
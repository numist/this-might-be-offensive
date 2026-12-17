<?php
	/* turns off notification emails (mentions, unread comments, new
	 * discussions) from the link at the bottom of one, without
	 * logging in. the link carries the user id and mentionUnsubscribeCode().
	 *
	 * GET only shows a button, so link scanners and prefetchers that open the
	 * link don't unsubscribe anyone. POST unsubscribes: the button, and mail
	 * clients doing RFC 8058 one-click unsubscribe from the List-Unsubscribe
	 * header, which POST to this URL. */
	set_include_path("..");
	require_once("offensive/assets/header.inc");
	require_once("admin/mysqlConnectionInfo.inc");
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/mentionNotify.inc");

	$userid = isset($_GET['u']) ? $_GET['u'] : "";
	$code = isset($_GET['c']) ? (string)$_GET['c'] : "";
	$valid = is_intger($userid) && $userid > 0 &&
	         tmbo_hash_equals(mentionUnsubscribeCode($userid), $code);

	$done = false;
	if($valid && $_SERVER['REQUEST_METHOD'] == "POST") {
		mentionNotifyStop($userid);
		$done = true;
	}

	header("Cache-Control: no-store");
	header("Referrer-Policy: no-referrer");
	if(!$valid) http_response_code(404);
?><!DOCTYPE html>
<html>
<head>
	<title>[this might be offensive] : notification emails</title>
	<?php include 'includes/meta.inc'; ?>
	<link rel="stylesheet" type="text/css" href="/styles/theme.css"/>
	<link rel="stylesheet" type="text/css" href="/styles/oldskool.css"/>
</head>
<body>
	<div class="contentbox">
		<div class="heading">notification emails</div>
		<div class="bluebox">
			<?php if(!$valid) { ?>
				<p>that unsubscribe link isn't right. turn notification emails off in your <a href="<?= Link::content("settings") ?>">settings</a> instead.</p>
			<?php } else if($done) { ?>
				<p>done. no more notification emails. you can turn them back on in your <a href="<?= Link::content("settings") ?>">settings</a>.</p>
			<?php } else { ?>
				<form method="post">
					<p>stop emailing me about mentions, unread comments and new discussions?</p>
					<input type="submit" value="stop these emails"/>
				</form>
			<?php } ?>
		</div>
	</div>
</body>
</html>

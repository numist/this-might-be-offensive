<?php
	// must match header.inc; see the note there.  this file includes nothing,
	// so the name is repeated rather than shared.
	session_name("TMBOSESS2");
	session_set_cookie_params(0, "/", "", true, true);
	session_start();

	/* logging out deletes the remember cookie, so a GET must not do it: link
	 * previews (a long press on iOS), prefetchers and links other people post
	 * all load this url. a GET gets a button that POSTs back here instead,
	 * which also keeps old bookmarks and the gis page's link working.
	 *
	 * same check as csrfValid() in functions.inc, which this file doesn't include.
	 */
	if(!isset($_SESSION['csrf']) || !is_string($_SESSION['csrf'])) {
		$_SESSION['csrf'] = bin2hex(random_bytes(16));
	}
	$valid = $_SERVER['REQUEST_METHOD'] == 'POST' &&
	         isset($_POST['csrf']) && is_string($_POST['csrf']) &&
	         hash_equals($_SESSION['csrf'], $_POST['csrf']);

	if($valid) {
		session_unset();
		// flags must match the ones issueRememberCookie() sets in logn.inc.
		setcookie( "remember", false, time()-4200, "/", "", true, true );
		// redirect to the main page
		header("Location: ./logn.php", true, 303);
		exit;
	}
?><!DOCTYPE html>
<html>
<head>
	<title>log out?</title>
	<meta name="viewport" content="width=device-width, initial-scale=1">
	<meta name="robots" content="noindex">
</head>
<body>
	<form method="post" action="logout.php">
		<input type="hidden" name="csrf" value="<?= htmlspecialchars($_SESSION['csrf']) ?>">
		<p><button type="submit">log out</button> <a href="./">never mind</a></p>
	</form>
</body>
</html>

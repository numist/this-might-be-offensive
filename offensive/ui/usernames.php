<?php
	/* Usernames for the find user box's suggestion list (offensive/js/finduser.js):
		names that start with q first, then names that contain it, at most 10,
		as a JSON array of strings. Prefix matches use the unique username index.
		The substring pass scans users, which is small, and only runs when the
		prefix pass comes up short. */
	set_include_path("../..");
	require_once("offensive/assets/header.inc");
	require_once("admin/mysqlConnectionInfo.inc");
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/functions.inc");

	mustLogIn();

	header("Content-Type: application/json; charset=utf-8");
	header("Cache-Control: private, max-age=60");

	$max = 10;
	$q = isset($_GET["q"]) && is_string($_GET["q"]) ? trim($_GET["q"]) : "";
	if(mb_strlen($q) < 2 || mb_strlen($q) > 64) {
		echo "[]";
		exit;
	}

	// LIKE wildcards in the query are literal
	$like = sqlEscape(addcslashes($q, "\\%_"));
	$live = "account_status != 'awaiting activation'";

	$names = array();
	$result = tmbo_query("SELECT username FROM users
		WHERE username LIKE '$like%' AND $live
		ORDER BY username LIMIT $max");
	while($row = mysqli_fetch_assoc($result)) {
		$names[] = $row["username"];
	}

	if(count($names) < $max) {
		$rest = $max - count($names);
		$result = tmbo_query("SELECT username FROM users
			WHERE username LIKE '%$like%' AND username NOT LIKE '$like%' AND $live
			ORDER BY username LIMIT $rest");
		while($row = mysqli_fetch_assoc($result)) {
			$names[] = $row["username"];
		}
	}

	echo json_encode($names);
?>

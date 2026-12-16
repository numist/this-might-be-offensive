<?php
	set_include_path("..");
	require_once("offensive/assets/header.inc");
	require_once( 'admin/mysqlConnectionInfo.inc' );
	require_once("offensive/assets/classes.inc");
	if(!isset($link) || !$link) $link = openDbConnection();

	/*
	 * favorites an upload or discussion, or takes it off the list: the heart
	 * forms that favoriteToggle() (functions.inc) puts on the pic and
	 * comments pages. a POST with the csrf token, so a link or another site
	 * can't change anyone's favorites. without JavaScript the form posts
	 * here and comes back to the page; offensive/js/favorites.js posts it
	 * with fetch and asks for JSON instead.
	 */

	mustLogIn();

	if($_SERVER['REQUEST_METHOD'] != "POST" || !csrfValid()) {
		trigger_error("rejected a favorite change that wasn't a POST with the right csrf token", E_USER_WARNING);
		header("HTTP/1.1 403 Forbidden");
		exit;
	}

	if(!array_key_exists("fileid", $_POST) || !is_intger($_POST['fileid'])) {
		header("HTTP/1.1 400 Bad Request");
		exit;
	}

	$upload = new Upload((int)$_POST['fileid']);
	if(!$upload->exists()) {
		header("HTTP/1.1 404 Not Found");
		exit;
	}

	$on = array_key_exists("on", $_POST) && $_POST['on'] == "1";
	me()->setFavorite($upload, $on);

	if(array_key_exists("HTTP_ACCEPT", $_SERVER) && strpos($_SERVER['HTTP_ACCEPT'], "application/json") !== false) {
		header("Content-Type: application/json");
		echo json_encode(array("fileid" => $upload->id(), "favorited" => $upload->favorited()));
		exit;
	}

	// back to the page the heart was on, if it was one of ours
	$back = $upload->type() == "topic" ? Link::thread($upload) : Link::upload($upload);
	if(array_key_exists("HTTP_REFERER", $_SERVER)) {
		$referer = parse_url($_SERVER['HTTP_REFERER']);
		if(is_array($referer) && isset($referer['host'])
		   && $referer['host'] === parse_url("//".$_SERVER['HTTP_HOST'], PHP_URL_HOST)) {
			$back = $_SERVER['HTTP_REFERER'];
		}
	}
	header("Location: $back", true, 303);
	exit;
?>
<?php
/*
 * Image search: the file search (content/findfile.inc) also finds pictures
 * that look like what was typed, through the CLIP service in
 * services/clip-search (see "CLIP IMAGE SEARCH" in DEPLOYING). The service
 * only answers with upload ids, best match first; the page loads and filters
 * the uploads from MariaDB like any other list.
 *
 * Off unless admin/.config sets clip_search_url. While clip_search_admin_only
 * is 1, only admins see it.
 */

// The service answers with at most this many uploads per search.
const IMAGE_SEARCH_MAX_RESULTS = 200;

// The file search shows this many of them, under the name matches.
const IMAGE_SEARCH_SHOWN = 100;

// A search on production's CPU takes about a second, more when others are
// queued ahead of it (the service runs one at a time). Past this, give the
// PHP worker back and tell the user to try again.
const IMAGE_SEARCH_TIMEOUT = 4;

/* True when this user can use image search. */
function imageSearchEnabled()
{
	global $config;
	if(!me() || !is_array($config) || empty($config["clip_search_url"])) {
		return false;
	}
	if(!empty($config["clip_search_admin_only"]) && me()->status() != "admin") {
		return false;
	}
	return true;
}

/* True when the file search should find pictures by what's in them instead
 * of by name: image search is enabled and its "image content" tab was picked
 * (images=1). It costs about a second, so it's only run when asked for. */
function imageSearchWanted()
{
	return imageSearchEnabled() && isset($_REQUEST["images"]) && $_REQUEST["images"] === "1";
}

/* Upload ids whose images best match $q, best first, at most
 * IMAGE_SEARCH_MAX_RESULTS. Throws 400 for an empty query, 429 when this user
 * already has a search running, 503 when the service is down or too slow. */
function imageSearchIds($q)
{
	global $config, $redis;

	$q = trim(preg_replace('/\s+/u', " ", $q));
	if($q === "") {
		throw new Exception("nothing to search for", 400);
	}

	// A search holds a PHP worker for up to IMAGE_SEARCH_TIMEOUT, so one at
	// a time per user. The lock expires on its own if this process dies.
	$lock = "imagesearch:lock:".me()->id();
	try {
		if(!$redis->set($lock, 1, "EX", IMAGE_SEARCH_TIMEOUT + 1, "NX")) {
			throw new Exception("you already have a search running", 429);
		}
	} catch(Predis\PredisException $e) {
		$lock = null; // no redis: search anyway, without the lock
	}

	// PHP keeps this user's session file locked until the page ends, which
	// would hold up their other pages for as long as the search takes, so
	// close it now. Its forms (log out, favorite) need the CSRF token saved
	// in it first.
	if(session_status() == PHP_SESSION_ACTIVE) {
		csrfToken();
		session_write_close();
	}

	try {
		$url = rtrim($config["clip_search_url"], "/")."/search?"
		      .http_build_query(["q" => $q, "k" => IMAGE_SEARCH_MAX_RESULTS]);
		$context = stream_context_create(["http" => [
			"timeout" => IMAGE_SEARCH_TIMEOUT,
			"ignore_errors" => true,
		]]);
		$body = @file_get_contents($url, false, $context);
	} finally {
		if($lock) {
			try {
				$redis->del($lock);
			} catch(Predis\PredisException $e) {
				// it expires anyway
			}
		}
	}

	$status = isset($http_response_header[0]) && preg_match('#^HTTP/\S+ (\d+)#', $http_response_header[0], $m)
	        ? (int)$m[1] : 0;
	$data = $body === false ? null : json_decode($body, true);
	if($status != 200 || !is_array($data) || !isset($data["ids"]) || !is_array($data["ids"])) {
		trigger_error("image search: ".($status ? "service answered $status" : "no answer from the service"), E_USER_WARNING);
		throw new Exception("image search isn't available", 503);
	}
	return array_map("intval", $data["ids"]);
}

/* The uploads for $ids, in that order, leaving out what this user shouldn't
 * see in a list: pending uploads and squelched uploaders. */
function imageSearchUploads($ids)
{
	if(count($ids) == 0) {
		return [];
	}
	$ids = array_map("intval", $ids);
	$squelched = array_map("intval", me()->squelched_list());
	$sql = "SELECT offensive_uploads.*,
				users.username AS user_username,
				offensive_count_cache.good AS goods, offensive_count_cache.bad AS bads,
				offensive_count_cache.tmbo AS tmbos, offensive_count_cache.comments
			FROM offensive_uploads, users, offensive_count_cache
			WHERE offensive_uploads.id IN (".implode(",", $ids).")
			AND offensive_uploads.type = 'image'
			AND offensive_uploads.status != 'pending'
			AND offensive_uploads.userid = users.userid
			AND offensive_count_cache.threadid = offensive_uploads.id"
			.(count($squelched) ? " AND offensive_uploads.userid NOT IN (".implode(",", $squelched).")" : "");
	$result = tmbo_query($sql);
	$byid = [];
	while($row = mysqli_fetch_assoc($result)) {
		$byid[(int)$row["id"]] = new Upload($row);
	}
	$uploads = [];
	foreach($ids as $id) {
		if(isset($byid[$id])) {
			$uploads[] = $byid[$id];
		}
	}
	return $uploads;
}
?>
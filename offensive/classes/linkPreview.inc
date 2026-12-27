<?php

/*
 * previews for links in comments, shown on hover, on tapping the button
 * before the link, or inline for everything (see theme.css).
 *
 * each provider maps urls it recognizes to a canonical url and an oEmbed
 * endpoint.  previews are only ever read from redis while rendering; a miss
 * renders a plain link and queues the fetch for after the response has been
 * sent, so a page never waits on a third party.  previews don't expire: one
 * older than REFRESH_AGE is still shown, and refreshed the same way, so a
 * link that has had a preview keeps it unless the provider says it's gone.
 * admin/linkPreviewBackfill.php fills the cache for links nobody has viewed.
 *
 * the server only ever requests a provider's own endpoint with a url it built
 * itself, never a url a user typed, so this can't be used to make tmbo fetch
 * arbitrary hosts.
 *
 * to add a provider, add an entry to providers(): "pattern" captures an id
 * from the url, "url" turns that id back into the canonical url (%s is the
 * id), and "oembed" is the provider's oEmbed endpoint.
 *
 * a youtube preview also gets the video's length when admin/.config has a
 * youtube_api_key (a YouTube Data API v3 key): oEmbed doesn't say how long a
 * video is.  one videos.list call covers a whole batch, at one quota unit.
 * without a key, previews have no length and nothing else changes.
 *
 * links to tmbo itself (a pic, a thread, or a comment in one) aren't fetched
 * or cached: internal() builds their previews from the database as the page
 * renders, leaving out what the viewer has chosen not to see.  nothing here
 * requests pic.php, whose GET moves the viewer's pickup link.
 */
class LinkPreview {
	const REFRESH_AGE = 2592000; // 30 days
	const MISS_TTL = 86400;      // the provider says no (deleted, private): retry daily
	const RETRY_TTL = 900;       // timeouts, rate limits, outages: retry soon
	const FETCH_TIMEOUT = 2;
	const MAX_FETCHES = 50;      // per request, fetched all at once
	const MAX_SERIAL_FETCHES = 10; // per request, one at a time without curl
	const MAX_INTERNAL = 20;     // tmbo links per request, a few queries each
	const QUOTE_LENGTH = 280;    // characters of a linked comment to show
	const VIDEOS_API = "https://www.googleapis.com/youtube/v3/videos?part=contentDetails&fields=items(id,contentDetails/duration)&maxResults=50";
	const MAX_VIDEOS = 50;       // ids per videos.list call

	private static $queue = array();
	private static $internal = 0;

	private static function providers() {
		return array(
			"youtube" => array(
				"pattern" => '/^https?:\/\/(?:(?:www|m|music)\.)?(?:youtube\.com\/(?:watch\?(?:.*&)?v=|shorts\/|embed\/|live\/|v\/)|youtu\.be\/)([A-Za-z0-9_-]{11})(?![A-Za-z0-9_-])/i',
				"url" => "https://www.youtube.com/watch?v=%s",
				"oembed" => "https://www.youtube.com/oembed?format=json&url=",
			),
		);
	}

	// returns array(provider, id) for a url some provider handles, or null.
	private static function identify($url) {
		foreach(self::providers() as $name => $provider) {
			if(preg_match($provider["pattern"], $url, $matches)) {
				return array($name, $matches[1]);
			}
		}
		return null;
	}

	private static function key($name, $id) {
		return "linkpreview:$name:$id";
	}

	/*
	 * the cached preview for $url (unescaped) as an array with "title",
	 * "provider", "fetched" and maybe "thumbnail", or null if there isn't one
	 * (yet).  a missing or stale preview is queued to be fetched.
	 */
	public static function get($url) {
		global $redis;

		$match = self::identify($url);
		if(!$match || !$redis) return null;

		$key = self::key($match[0], $match[1]);
		try {
			$cached = $redis->get($key);
		} catch(Exception $e) {
			trigger_error("link preview cache: ".$e->getMessage(), E_USER_NOTICE);
			return null;
		}

		if($cached === null) {
			self::enqueue($key, $match, null);
			return null;
		}

		$preview = json_decode($cached, true);
		if(!is_array($preview) || !isset($preview["title"])) return null;
		// previews cached before they had a fetch time count as stale
		if(!isset($preview["fetched"]) || $preview["fetched"] < time() - self::REFRESH_AGE ||
		   self::wantsDuration($match[0], $preview)) {
			self::enqueue($key, $match, $preview);
		}
		return $preview;
	}

	/*
	 * $link (the <a> for $url, unescaped) with its preview: a button before it
	 * that opens the preview as a popover, and the preview after it, in a
	 * span that keeps the button on the line where the link starts
	 * (theme.css).  $id must be unique on the page.  $link alone if there is
	 * no preview.
	 */
	public static function html($url, $id, $link) {
		$preview = self::internal($url);
		if($preview === null) $preview = self::get($url);
		if(!$preview) return $link;

		$img = "";
		if(isset($preview["thumbnail"])) {
			// with a size, the preview shows the whole picture (theme.css)
			$size = isset($preview["width"]) ? ' width="'.$preview["width"].'" height="'.$preview["height"].'"' : "";
			$img = '<img src="'.htmlEscape($preview["thumbnail"]).'"'.$size.' alt="" loading="lazy" referrerpolicy="no-referrer" />';
		}
		$duration = empty($preview["duration"]) ? "" : " · ".self::formatDuration($preview["duration"]);
		if(isset($preview["quote"])) {
			// a linked comment leads with what it says, and its thread goes
			// in the byline so it doesn't read as more of the comment.  its
			// line breaks are <br />s, not newlines, because
			// Comment::HTMLcomment() runs nl2br() over all of this after.
			$body = "<blockquote>".str_replace("\n", "<br />", htmlEscape($preview["quote"]))."</blockquote>".
			        "<small>".htmlEscape($preview["provider"])." in <cite>".htmlEscape($preview["title"])."</cite>";
		} else {
			$body = $img."<span>".htmlEscape($preview["title"])."</span><small>".htmlEscape($preview["provider"]).$duration;
		}
		return '<span><button type="button" popovertarget="'.$id.'" aria-label="preview"></button>'.$link.
		       '<span id="'.$id.'" popover>'.$body.' <label for="link_previews">hide</label></small></span></span>';
	}

	/*
	 * the preview for a link to tmbo itself: a pic (pages/pic.php?id=), a
	 * thread (?c=comments&fileid=), or a comment in one (a thread link ending
	 * in #commentid).  null if $url isn't one of those, false if it is but
	 * there's nothing to show: it's gone, its poster is squelched, or this
	 * page already has MAX_INTERNAL.
	 */
	private static function internal($url) {
		$parts = parse_url($url);
		if(!$parts || !isset($parts["host"]) || !isset($parts["path"]) || !self::local($parts)) {
			return null;
		}
		$query = array();
		if(isset($parts["query"])) parse_str($parts["query"], $query);

		// a link in a comment runs to the next space, so it can end in
		// punctuation: take the leading digits and ignore what follows
		$number = function($from, $key) {
			if(!isset($from[$key]) || !is_string($from[$key])) return 0;
			return preg_match('/^\d{1,10}/', $from[$key], $m) ? (int)$m[0] : 0;
		};

		$commentid = 0;
		if($parts["path"] == "/offensive/pages/pic.php") {
			$fileid = $number($query, "id");
		} else if(preg_match('/^\/offensive\/(?:index\.php)?$/', $parts["path"]) &&
		          isset($query["c"]) && $query["c"] === "comments") {
			$fileid = $number($query, "fileid");
			$commentid = $number($parts, "fragment");
		} else {
			return null;
		}
		if(!$fileid) return null;

		if(self::$internal >= self::MAX_INTERNAL) return false;
		self::$internal++;

		$upload = new Upload($fileid);
		if(!$upload->exists() || $upload->squelched()) return false;

		$tags = ($upload->is_nsfw() ? "[nsfw]" : "").($upload->is_tmbo() ? "[tmbo]" : "");
		$title = ($tags ? "$tags " : "").$upload->filename();

		if($commentid) {
			$comment = new Comment($commentid);
			// a comment from another thread isn't there when the link opens,
			// so preview the thread instead
			if($comment->exists() && $comment->upload()->id() == $upload->id()) {
				$commenter = $comment->commenter();
				if(me() && me()->squelched($commenter)) return false;

				// keep its line breaks but not blank lines, which would use
				// up the few lines the preview shows
				$quote = str_replace(array("\r\n", "\r"), "\n", $comment->text());
				$quote = preg_replace('/[^\S\n]+/u', " ", $quote);
				$quote = trim(preg_replace('/ ?\n[\n ]*/u', "\n", $quote));
				if($quote == "" && $comment->vote()) $quote = "[ ".$comment->vote()." ]";
				if(mb_strlen($quote) > self::QUOTE_LENGTH) {
					$quote = rtrim(mb_substr($quote, 0, self::QUOTE_LENGTH - 1))."\u{2026}";
				}

				$preview = array(
					"title" => $title,
					"provider" => "comment by ".$commenter->username(),
				);
				if($quote != "") $preview["quote"] = $quote;
				return $preview;
			}
		}

		$kinds = array("image" => "pic", "topic" => "discussion", "audio" => "audio", "avatar" => "yearbook");
		$type = $upload->type();
		$preview = array(
			"title" => $title,
			"provider" => (isset($kinds[$type]) ? $kinds[$type] : $type)." by ".$upload->uploader()->username(),
		);
		// the image itself, not pic.php, and not one the viewer filters out
		if(in_array($type, array("image", "avatar")) && !$upload->filtered_nsfw() &&
		   !$upload->filtered_tmbo() && $upload->file() != "") {
			$preview["thumbnail"] = $upload->URL();
			list($width, $height) = $upload->dimensions();
			if(is_int($width) && is_int($height) && $width > 0 && $height > 0) {
				$preview["width"] = $width;
				$preview["height"] = $height;
			}
		}
		return $preview;
	}

	// whether parse_url() $parts are for this site.  Comment::HTMLcomment()
	// has already pointed links to every tmbo domain at the one being viewed.
	private static function local($parts) {
		if(!isset($_SERVER["HTTP_HOST"])) return false;
		$host = strtolower($parts["host"]).(isset($parts["port"]) ? ":".$parts["port"] : "");
		return $host == strtolower($_SERVER["HTTP_HOST"]);
	}

	private static function enqueue($key, $match, $preview) {
		if(empty(self::$queue)) {
			register_shutdown_function(array("LinkPreview", "fetchQueued"));
		}
		self::$queue[$key] = array("match" => $match, "preview" => $preview);
	}

	public static function fetchQueued() {
		// only fetch once the visitor has their page.  without fpm there's no
		// way to do that, so leave the links plain rather than slow the page.
		if(!function_exists("fastcgi_finish_request")) return;
		// fastcgi_finish_request() doesn't release the session lock, and this
		// visitor's next request would wait on it.
		if(session_status() == PHP_SESSION_ACTIVE) session_write_close();
		fastcgi_finish_request();

		self::fetch(function_exists("curl_multi_init") ? self::MAX_FETCHES : self::MAX_SERIAL_FETCHES);
	}

	// how many links are waiting to be fetched
	public static function queued() {
		return count(self::$queue);
	}

	/*
	 * fetches up to $max queued previews, missing ones before stale ones, and
	 * caches what comes back.  returns the response status of each fetch
	 * (0 for no response) by cache key; links another request is already
	 * fetching are skipped and left out.
	 */
	public static function fetch($max) {
		global $redis;

		$providers = self::providers();
		$missing = array_filter(self::$queue, function($q) { return $q["preview"] === null; });
		$batch = array_slice($missing + self::$queue, 0, $max, true);
		self::$queue = array_diff_key(self::$queue, $batch);

		$statuses = array();
		try {
			$urls = array();
			foreach($batch as $key => $q) {
				// another request is already fetching this one
				if(!$redis->set("$key:lock", 1, "EX", 60, "NX")) continue;

				list($name, $id) = $q["match"];
				$urls[$key] = $providers[$name]["oembed"].rawurlencode(sprintf($providers[$name]["url"], $id));
			}

			$responses = function_exists("curl_multi_init") ? self::requestAll($urls) : array_map(array("LinkPreview", "request"), $urls);
			$previews = array();
			foreach($responses as $key => $response) {
				$previews[$key] = $response[0] == 200 ? self::parse($batch[$key]["match"][0], $response[1]) : null;
			}
			$previews = self::addDurations($previews, $batch);

			foreach($responses as $key => $response) {
				$status = $response[0];
				$statuses[$key] = $status;
				$old = $batch[$key]["preview"];
				$preview = $previews[$key];
				// a bad id, a private video, or a deleted one won't change soon.
				// anything else (no answer, 429, 5xx) might.
				$gone = $status == 200 || in_array($status, array(400, 401, 404));
				if($preview) {
					$preview["fetched"] = time();
					$redis->set($key, json_encode($preview));
				} else if($gone) {
					$redis->setex($key, self::MISS_TTL, json_encode(new stdClass()));
				} else if($old) {
					// keep showing it, and try again in RETRY_TTL
					$old["fetched"] = time() - self::REFRESH_AGE + self::RETRY_TTL;
					$redis->set($key, json_encode($old));
				} else {
					$redis->setex($key, self::RETRY_TTL, json_encode(new stdClass()));
				}
				$redis->del("$key:lock");
			}
		} catch(Exception $e) {
			trigger_error("link preview cache: ".$e->getMessage(), E_USER_NOTICE);
		}
		return $statuses;
	}

	/*
	 * GETs every url at once.  returns array(status, body) by the same keys;
	 * status is 0 if there was no response in time.  handles are freed when
	 * they go out of scope (curl_close() does nothing since php 8).
	 */
	private static function requestAll($urls) {
		$multi = curl_multi_init();
		$handles = array();
		foreach($urls as $key => $url) {
			$handle = curl_init($url);
			curl_setopt_array($handle, array(
				CURLOPT_RETURNTRANSFER => true,
				CURLOPT_FOLLOWLOCATION => true,
				CURLOPT_MAXREDIRS => 3,
				CURLOPT_PROTOCOLS => CURLPROTO_HTTPS,
				CURLOPT_REDIR_PROTOCOLS => CURLPROTO_HTTPS,
				CURLOPT_TIMEOUT => self::FETCH_TIMEOUT,
				CURLOPT_HTTPHEADER => array("Accept: application/json"),
			));
			curl_multi_add_handle($multi, $handle);
			$handles[$key] = $handle;
		}

		do {
			$status = curl_multi_exec($multi, $running);
			if($running) curl_multi_select($multi);
		} while($running && $status == CURLM_OK);

		$responses = array();
		foreach($handles as $key => $handle) {
			// the response code is 0 when there was no response
			$responses[$key] = array(curl_getinfo($handle, CURLINFO_RESPONSE_CODE),
			                         (string)curl_multi_getcontent($handle));
			curl_multi_remove_handle($multi, $handle);
		}
		return $responses;
	}

	// GETs $url without curl.  returns array(status, body) like requestAll().
	private static function request($url) {
		$context = stream_context_create(array("http" => array(
			"timeout" => self::FETCH_TIMEOUT,
			"ignore_errors" => true,
			"header" => "Accept: application/json\r\n",
		)));
		$body = @file_get_contents($url, false, $context);
		// $http_response_header holds every response along any redirects;
		// the status line we care about is the last one.
		$status = array();
		if(isset($http_response_header)) {
			$status = preg_grep('/^HTTP\//', $http_response_header);
		}
		if($body === false || !preg_match('/^HTTP\/\S+ (\d{3})\b/', (string)end($status), $m)) {
			return array(0, "");
		}
		return array((int)$m[1], $body);
	}

	// the youtube api key from admin/.config, or null if there isn't one
	private static function youtubeKey() {
		global $config;
		if(!is_array($config) || empty($config["youtube_api_key"]) || !is_string($config["youtube_api_key"])) {
			return null;
		}
		return $config["youtube_api_key"];
	}

	/*
	 * whether a cached youtube $preview should be fetched again to get its
	 * length: there's a key now but there wasn't when it was fetched, or the
	 * length lookup failed.  waits RETRY_TTL so a failing lookup isn't retried
	 * on every view.
	 */
	private static function wantsDuration($name, $preview) {
		return $name == "youtube" && !array_key_exists("duration", $preview) && self::youtubeKey() !== null &&
		       isset($preview["fetched"]) && $preview["fetched"] < time() - self::RETRY_TTL;
	}

	/*
	 * $previews (parsed oEmbed previews by cache key, null where there was
	 * none) with "duration" (seconds) added to youtube ones, using one
	 * videos.list call.  a video the api answers for without a length (a live
	 * stream says P0D) gets 0, so it isn't asked about again; if the call
	 * fails, previews are left without "duration" and asked about again later.
	 */
	private static function addDurations($previews, $batch) {
		$key = self::youtubeKey();
		if($key === null) return $previews;

		$ids = array();
		foreach($previews as $cacheKey => $preview) {
			list($name, $id) = $batch[$cacheKey]["match"];
			if($preview && $name == "youtube") $ids[$cacheKey] = $id;
		}
		if(empty($ids)) return $previews;

		foreach(array_chunk($ids, self::MAX_VIDEOS, true) as $chunk) {
			$url = self::VIDEOS_API."&id=".implode(",", $chunk)."&key=".rawurlencode($key);
			list($status, $body) = function_exists("curl_multi_init") ? self::requestAll(array($url))[0] : self::request($url);
			$data = $status == 200 ? json_decode($body, true) : null;
			if(!is_array($data) || !isset($data["items"]) || !is_array($data["items"])) {
				// 403 is usually the day's quota running out
				trigger_error("link preview: youtube videos.list answered $status", E_USER_NOTICE);
				continue;
			}

			$durations = array();
			foreach($data["items"] as $item) {
				if(isset($item["id"], $item["contentDetails"]["duration"]) && is_string($item["contentDetails"]["duration"])) {
					$durations[$item["id"]] = self::parseDuration($item["contentDetails"]["duration"]);
				}
			}
			foreach($chunk as $cacheKey => $id) {
				$previews[$cacheKey]["duration"] = isset($durations[$id]) ? $durations[$id] : 0;
			}
		}
		return $previews;
	}

	// seconds in an ISO 8601 duration like PT1H2M3S or P1DT2H, 0 if it isn't one
	private static function parseDuration($iso) {
		if(!preg_match('/^P(?:(\d+)D)?(?:T(?:(\d+)H)?(?:(\d+)M)?(?:(\d+)S)?)?$/', $iso, $m)) {
			return 0;
		}
		$m = array_pad($m, 5, "");
		return (int)$m[1] * 86400 + (int)$m[2] * 3600 + (int)$m[3] * 60 + (int)$m[4];
	}

	// 3:33, or 1:02:03 for an hour or more
	private static function formatDuration($seconds) {
		$seconds = (int)$seconds;
		$h = intdiv($seconds, 3600);
		$m = intdiv($seconds % 3600, 60);
		$s = $seconds % 60;
		return $h ? sprintf("%d:%02d:%02d", $h, $m, $s) : sprintf("%d:%02d", $m, $s);
	}

	// the preview in an oEmbed response, or null if it doesn't have one.
	private static function parse($name, $body) {
		$data = json_decode($body, true);
		if(!is_array($data) || !isset($data["title"]) || !is_string($data["title"])) {
			return null;
		}

		$preview = array(
			"title" => mb_substr($data["title"], 0, 200),
			"provider" => isset($data["provider_name"]) && is_string($data["provider_name"]) ?
			              $data["provider_name"] : $name,
		);
		if(isset($data["thumbnail_url"]) && is_string($data["thumbnail_url"]) &&
		   preg_match('/^https:\/\/[^\s"\'<>]+$/', $data["thumbnail_url"])) {
			$preview["thumbnail"] = $data["thumbnail_url"];
		}
		return $preview;
	}
}

?>
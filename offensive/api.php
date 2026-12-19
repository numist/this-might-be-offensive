<?php
	set_include_path("..");
	// set up the normal TMBO environment
	require_once( 'offensive/assets/header.inc' );
	require_once( "offensive/assets/activationFunctions.inc" );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/functions.inc");
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");

	class ApiError {
		private $msg;

		function __construct($errmsg) {
			$this->msg = $errmsg;
		}

		public function api_data() {
			return $this->msg;
		}
	}

	function called_by_api() {
		return true;
	}

	function _api_exception_handler($e) {
		if(is_null($e)) return;

		$responses = array(
			"400" => "HTTP/1/0 400 Bad Request",
			"401" => "HTTP/1/0 401 Unauthorized",
			"403" => "HTTP/1/0 403 Forbidden",
			"404" => "HTTP/1/0 404 Not Found",
			"409" => "HTTP/1/0 409 Conflict",
			"422" => "HTTP/1/0 422 Unprocessable Entity",
			"429" => "HTTP/1/0 429 Too Many Requests",
			"500" => "HTTP/1/0 500 Internal Server Error",
			"502" => "HTTP/1/0 502 Bad Gateway",
			"503" => "HTTP/1/0 503 Service Unavailable"
		);

		$shortfile = (strlen($e->getFile()) > 25 ?
	         "...".substr($e->getFile(), -22) : $e->getFile());

		error_log($shortfile.":".$e->getLine().":[".$e->getCode()."] ".$e->getMessage());

		$code = array_key_exists("{$e->getCode()}", $responses) ? $e->getCode() : 500;
		header($responses["$code"]);
		if($code != 500) {
			send(new ApiError($e->getMessage()));
		} else {
			send("kaboom.");
		}
		exit;
	}
	set_exception_handler("_api_exception_handler");

	require_once("offensive/assets/argvalidation.inc");

	// get function name and return type
	$broken = explode("/", $_SERVER["REQUEST_URI"]);
	$call = array_pop($broken);
	list($func, $rtype) = explode(".", $call);
	if(strpos($rtype, "?") !== false) {
		$broken = explode("?", $rtype);
		$rtype = array_shift($broken);
	}

	// return type validation and definitions:
	require_once("offensive/assets/output/json.inc");
	require_once("offensive/assets/output/php.inc");
	require_once("offensive/assets/output/plist.inc");
	require_once("offensive/assets/output/xml.inc");
	$rtype = strtolower($rtype);
	if(!is_callable("tmbo_".$rtype."_encode")) {
		header("HTTP/1.0 400 Bad Request");
		header("Content-type: text/plain");
		echo "unsupported return format $rtype.";
		exit;
	}

	// validate the function call is valid
	if(!is_callable("api_".$func)) {
		throw new Exception("the function you requested ($func) was not found on this server.", 404);
	}

	// authentication
	if($func != "login") {
		mustLogIn(array("prompt" => "http",
		                "token" => null));
	}

/**
	Helper functions.
*/

	/*
	 * coerce values of an array from strings to the appropriate PHP types.
	 */
	function format_data(&$data) {
		global $rtype;

		if(is_object($data)) return;

		if(is_array($data)) {
			foreach($data as $key => $val) {
				format_data($data[$key]);
			}
		/* plists get a special date format as their output,
		 * due to spec restrictions.
		 */
		} else if(strtotime($data) > 0 && !is_numeric($data) && $rtype == "plist") {
			$data = gmdate('c', strtotime($data));
		} else if(is_numeric($data)) {
			if(is_intger($data)) {
				$data = (int)$data;
			} else {
				$data = (double)$data;
			}
		} else if($data === "true") {
			$data = true;
		} else if($data === "false") {
			$data = false;
		}
		if(is_string($data) && $rtype == "xml") {
			$data = str_replace(array("&", "<", ">"), array("&amp;", "&lt;", "&gt;"), $data);
		}
	}

	/*
	 * return php data to the caller in the format requested.
	 */
	require_once("offensive/assets/conditionalGet.inc");
	function send($ret) {
		global $rtype;

		// get the newest timestamp in the dataset (if possible) and conditional GET.
		// an edited comment keeps its timestamp, so its modified() counts instead.
		$modified = function($val) {
			return method_exists($val, "modified") ? $val->modified() : $val->timestamp();
		};
		if(is_object($ret) && method_exists($ret, "timestamp")) {
				conditionalGet($modified($ret));
		} else if(is_array($ret) && count($ret) > 0) {
			$timestamp = 0;
			foreach($ret as $val) {
				if(is_object($val) && method_exists($val, "timestamp") &&
				   // this line is silly, but it avoids an extra call to strtotime.
				   ($tmpstamp = strtotime($modified($val))) > $timestamp) {
					$timestamp = $tmpstamp;
				}
			}
			if($timestamp > 0) {
				conditionalGet($timestamp);
			}
		}

		$send_html = isset($_REQUEST['html']) && $_REQUEST['html'] == '1';

		// send the data back
		if(in_array($rtype, array("plist", "xml"))) {
			header("Content-type: text/xml");
		} else if($rtype == "json") {
			header("Content-type: text/json");
		} else {
			header("Content-type: text/plain");
		}

		// allow XHR/Fetch requests (CORS)
		header("Access-Control-Allow-Origin: *");

		echo call_user_func("tmbo_".$rtype."_encode", $ret, $send_html);
		exit;
	}

/**
	API functions
*/
	call_user_func("api_".$func);

	/**
	 * @method getuploads
	 * Get one or more uploads' metadata, including (if possible) links to the uploaded files themselves, and their thumbnails.
	 * @param type string optional {"image", "topic", "avatar", "audio"} Get uploads of this type.
	 * @param userid integer optional Get uploads posted by this user.
	 * @param after date optional Get uploads newer than this.
	 * @param before date optional Get uploads older than this.
	 * @param max integer optional Get uploads before this fileid, inclusive.
	 * @param since integer optional Get uploads since this fileid, inclusive.
	 * @param sort string optional {"date_desc", "date_asc", "votes_asc", "votes_desc", "comments_asc", "comments_desc", "activity_asc", "activity_desc", "commented_desc", "favorites_desc"} Default:"date_desc" Result sorting. Sort by vote does not consider [-]. commented_desc is by the newest comment with text, and leaves out uploads without one. favorites_desc is by how many users favorited it, and leaves out uploads no one did.
	 * @param limit limit optional Default and maximum is 200.
	 * @param nsfw integer optional {"0", "1"} Set to 0, suppresses posts that are not safe for work. Set to 1, only returns results that are not safe for work.
	 * @param tmbo integer optional {"0", "1"} Set to 0, suppresses posts that might be offensive. Set to 1, only returns results that might be offensive.
	 * @return Array of Upload objects.
	 * @example type=image&nsfw=0&sort=date_asc&limit=3,10
	 * @see getupload
	 */
	function api_getuploads() {
		send(core_getuploads($_REQUEST));
	}

	function api_getchanges() {
		global $redis;
		$since = check_arg("since", "integer");
		handle_errors();
		$changes = $redis->lrange("changelog", 0, 100);
		$ret_changes = array();
		foreach ($changes as $change) {
			$entry = explode(":", $change, 3);
			if(count($entry) == 3 && $since < $entry[1]) {
				$ret_changes[$entry[1]] = $entry[2];
			} else {
				break;
			}
		}
		send($ret_changes);
	}

	/**
	 * @method getupload
	 * Get an upload's metadata, including (if possible) links to the uploaded files themselves, and their thumbnails.
	 *
	 * Calling this function updates your pickuplink.
	 *
	 * @param fileid integer required Get upload with this id.
	 * @return A singleton Upload object or an Error object if upload does not exist.
	 * @example fileid=2
	 * @example fileid=112
	 * @see getuploads
	 */
	function api_getupload() {
		global $uploadsql;

		$arg = check_arg("fileid", "integer");
		handle_errors();

		send(core_getupload($arg));
	}

	/**
	 * @method getyearbook
	 * Get upload metadata for one or more users' current avatars.
	 *
	 * To access non-current avatars, use getuploads(type=avatar).
	 *
	 * @param userid integer optional Get the current avatar for this user only.
	 * @param limit limit optional Default and maximum is 200.
	 * @param sort string optional {"date_desc", "date_asc", "uname_asc","uname_desc"} Default:"uname_desc" Sort by username or upload date.
	 * @return A singleton Upload object if userid is specified, an array of Upload objects otherwise. Returns false if the userid does not exist.
	 * @example userid=2054
	 * @example limit=2&sort=date_asc
	 * @see getuploads
	 */
	function api_getyearbook() {
		send(core_getyearbook($_REQUEST));
	}

	/**
	 * @method getuser
	 * Get a user's metadata.
	 *
	 * @param userid integer optional Get metadata for this user. Defaults to the current user.
	 * @return If the userid exists, returns a user metadata object. Returns false if the userid does not exist.
	 * @example userid=151
	 */
	function api_getuser() {
		$userid = check_arg("userid", "integer", null, false);
		handle_errors();

		if(!$userid) {
			assert('me()');
			$userid = me()->id();
		}

		$ret = new User($userid);

		if($ret->exists()) {
			send($ret);
		} else {
			send(new ApiError("user $userid does not exist"));
		}
	}

	/**
	 * @method getposse
	 * Get a user's posse.
	 *
	 * @param userid integer optional Get metadata for this user. Defaults to the current user.
	 * @return If the userid exists, returns a possibly-empty array of user metadata objects. Returns false if userid does not exist.
	 * @example userid=2054
	 * @example userid=22
	 * @see getuser
	 */
	function api_getposse() {
		$userid = check_arg("userid", "integer", null, false);
		handle_errors();

		if($userid === false) {
			assert('me()');
			$userid = me()->id();
		}

		send(id(new User($userid))->posse());
	}

	/**
	 * @method login
	 * Establish a session for future requests and/or generate a token.
	 *
	 * The token is named after the user-agent of the requesting application and can be revoked by the user at any time in /offensive/?c=settings.
	 *
	 * @param username string required User's name.
	 * @param password string required User's password.
	 * @param gettoken integer optional {"0", "1"} Do you want to generate a new token?
	 * @return a token object or the metadata for the current user.
	 * @example username=jonxp&password=tester
	 * @example username=ray&password=tester&gettoken=1
	 * @see getuser
	 * @see logout
	 */
	function api_login() {
		$username = check_arg("username", "string");
		$password = check_arg("password", "string");
		$token = check_arg("gettoken", "integer", null, false, array("0", "1"));
		handle_errors();
		session_unset();

		$loggedin = login(array("u/p" => array($username, $password)));
		if($loggedin === false) {
			global $login_message;
			throw new Exception($login_message, 401);
		} else if($loggedin === null) {
			global $login_message;
			throw new Exception($login_message, 503);
		}

		// XXX: do not create a session if this is set!
		if($token) {
			$agent = array_key_exists("HTTP_USER_AGENT", $_SERVER) ?
			         trim($_SERVER['HTTP_USER_AGENT']) :
			         " (no name)";
			send(core_createtoken($agent));
		} else {
			assert('me()');
			$_REQUEST['userid'] = me()->id();
			api_getuser();
		}
	}

	/**
	 * @method logout
	 * Destroys the current session and invalidates the rememberme cookie.
	 *
	 * Unnecessary if you are only using a token to authenticate, which doesn't create a login session.
	 *
	 * @return true
	 * @example
	 * @see login
	 */
	function api_logout() {
		session_unset();
		send(true);
	}

	/**
	 * @method getcomments
	 *
	 *
	 * @param votefilter string optional Can contain any of "+-xrc" in any order. Other characters are ignored. Applies the following filters:
	 * •&nbsp;<b>+</b> - vote is 'this is good'.
	 * •&nbsp;<b>-</b> - vote is 'this is bad'.
	 * •&nbsp;<b>x</b> - vote includes 'this might be offensive'.
	 * •&nbsp;<b>r</b> - vote includes 'this is a repost'.
	 * •&nbsp;<b>c</b> - comment is not empty.
	 * @param userid integer optional Get comments made by this user only.
	 * @param after date optional Get comments newer than this date.
	 * @param before date optional Get comments older than this date.
	 * @param idmin integer optional Get comments after this commentid, inclusive.
	 * @param idmax integer optional Get comments before this commentid, inclusive.
	 * @param id integer optional Get comment with this id.
	 * @param threadmin integer optional Get comments from threads after this one, inclusive.
	 * @param threadmax integer optional Get comments from threads before this one, inclusive.
	 * @param thread integer optional Get comments from this thread.
	 * @param sort string optional {"date_desc", "date_asc"} Default:"date_desc" Sort by comment date.
	 * @param limit limit optional Default and maximum is 200.
	 * @return An array of comment objects.
	 * @example thread=112
	 */
	function api_getcomments() {
		send(core_getcomments($_REQUEST));
	}

	/**
	 * @method postcomment
	 * Post a comment to a thread.
	 *
	 * All parameters to this function are processed via the POST method, to prevent malicious votes via link shorteners.
	 *
	 * No examples yet pending doc system support for POST in examples. Sorry.
	 *
	 * @param fileid integer required Post comment to this thread.
	 * @param comment string optional Comment text.
	 * @param vote string optional {"this is good", "this is bad", "novote"} Default:"novote" The intended vote.
	 * @param offensive integer optional {1, 0} Default: 0 Vote [this might be offensive].
	 * @param repost integer optional {1, 0} Default: 0 Vote [this is a repost].
	 * @param subscribe integer optional {1, 0} Default: 1 if vote is "this is bad" or comment is not empty, 0 otherwise. Setting to 1 ensures thread subscription, setting to 0 does nothing (the default will override argument of 0).
	 * @return Comment object or false if nothing was added to the database.
	 */
	function api_postcomment() {
		check_arg("fileid", "integer", $_POST);
		check_arg("comment", "string", $_POST, false);
		check_arg("vote", "string", $_POST, false, array("this is good", "this is bad", "novote"));
		check_arg("offensive", "integer", $_POST, false, array("1", "0"));
		check_arg("repost", "integer", $_POST, false, array("1", "0"));
		check_arg("subscribe", "integer", $_POST, false, array("1", "0"));
		handle_errors();
		assert('me()');
		assert('id(new Upload($_POST["fileid"]))->exists()');

		send(core_postcomment($_POST));
	}

	/**
	 * @method begineditcomment
	 * Open one of your own comments for editing.
	 *
	 * A comment can be edited for a few minutes after it was posted or last edited, if the site allows editing at all (403 otherwise). Opening it starts an edit session: a save is accepted until the session ends, even if the time to start an edit has run out meanwhile. Opening it again gets the same session, not a new one.
	 *
	 * All parameters to this function are processed via the POST method.
	 *
	 * @param id integer required The comment to edit.
	 * @return An object with the comment's id, its revision (pass it to editcomment), its raw text as comment, its vote (null for none), and the seconds left to save the edit.
	 */
	function api_begineditcomment() {
		check_arg("id", "integer", $_POST);
		handle_errors();

		send(core_begineditcomment($_POST));
	}

	/**
	 * @method editcomment
	 * Change the text or the vote of one of your own comments.
	 *
	 * Accepted while the comment can still be edited (see begineditcomment), or while your edit session for it lasts. The text and vote it replaces stay in the comment's history (getcommentrevisions). An edit can't empty a comment (400). 403 once it's too late, 409 if the comment was edited somewhere else since the revision you give.
	 *
	 * All parameters to this function are processed via the POST method.
	 *
	 * @param id integer required The comment to edit.
	 * @param comment string optional The new text. Leave it out to keep the text. A comment without text can't get any.
	 * @param vote string optional "this is good", "this is bad" or "novote". Leave it out to keep the vote. A vote can be switched, or dropped from a comment with text, but not added.
	 * @param revision integer optional The revision the new text was edited from, as begineditcomment returned it.
	 * @return The edited comment object.
	 */
	function api_editcomment() {
		check_arg("id", "integer", $_POST);
		check_arg("comment", "string", $_POST, false);
		check_arg("vote", "string", $_POST, false, array("this is good", "this is bad", "novote"));
		check_arg("revision", "integer", $_POST, false);
		handle_errors();

		send(core_editcomment($_POST));
	}

	/**
	 * @method getcommentrevisions
	 * The text of a comment over time, oldest first. The last is the current text. Only comments that were edited have more than one.
	 *
	 * @param id integer required The comment.
	 * @return An array of objects with revision, timestamp (when that version was written), comment (raw text), vote (null for none), html (starting with the vote), and diff (html marking what that version changed from the one before it with del and ins; null for the first).
	 * @example id=1
	 */
	function api_getcommentrevisions() {
		check_arg("id", "integer", $_REQUEST);
		handle_errors();

		send(core_getcommentrevisions($_REQUEST));
	}

	// XXX: unimplemented
	function api_postupload() {
		$type = check_arg("type", "string", null, true, array("avatar", "image"));
		// XXX: FIX THIS TO WORK RIGHT!
		check_arg("filename", "string", $_FILE);
		$filename = check_arg("filename", "string", $_POST, false);
		$comment = check_arg("comment", "string", $_POST);
		$nsfw = check_arg("nsfw", "integer", $_POST, false, array("0", "1"));
		$tmbo = check_arg("tmbo", "integer", $_POST, false, array("0", "1"));
		handle_errors();

		// XXX: this will have to call some uploader helper functions to cooperate with the upload page.

		throw new Exception("unimplemented", 404);
	}

	// XXX: unimplemented
	function api_posttopic() {
		$title = check_arg("title", "string", $_POST);
		$comment = check_arg("comment", "string", $_POST, false);
		handle_errors();

		throw new Exception("unimplemented", 404);
	}

	/**
	 * @method searchcomments
	 *
	 * Search comment text. Words are all required, "quoted phrases" must appear as written, small words included (always required, or excluded with -"..."), -word excludes, "or" between words matches either, and word* matches as a prefix (always required, or excluded with -word*; "or" doesn't apply to it). Very common words like "the" are ignored. Comments by users you have squelched are left out. Results stop after the first 10000. One search at a time per user (429 otherwise).
	 *
	 * @param q string required What to search for.
	 * @param sort string optional {"date_desc", "relevance"} Default:"date_desc" Newest first, or best match first. A relevance search for a very common word can time out (422).
	 * @param limit limit optional Default and maximum is 200.
	 * @return An array of comment objects.
	 * @example q=cat
	 */
	function api_searchcomments() {
		send(core_searchcomments($_REQUEST));
	}

	/**
	 * @method searchuser
	 *
	 * Find a user by username.
	 *
	 * @param q string required Full or partial username.
	 * @param limit limit optional Default and maximum is 200.
	 * @return Array of User objects matching query string.
	 * @example q=max&limit=3
	 * @see getuser
	 */
	function api_searchuser() {
		send(core_searchuser($_REQUEST));
	}

	/**
	 * @method searchuploads
	 *
	 * Find an upload by filename.
	 *
	 * @param q string required Full or partial filename.
	 * @param limit limit optional Default and maximum is 200.
	 * @param type string optional {"image", "topic", "avatar", "audio"} Find only uploads of this type.
	 * @return Array of Upload objects matching query string.
	 * @example q=weekend&limit=5
	 * @see login
	 */
	function api_searchuploads() {
		send(core_searchuploads($_REQUEST));
	}

	// XXX: unimplemented
	function api_invite() {
		$email = check_arg("email", "string", $_REQUEST);
		handle_errors();

		throw new Exception("unimplemented", 404);
	}

	/**
	 * @method getlocation
	 *
	 * Get the reported location of one or more maxxers.
	 *
	 * This data is user-reported, so it's likely that everyone is lying.
	 *
	 * The format of the data returned from this call is unstable and subject to change. Do not use this in a shipping application.
	 *
	 * @param userid integer optional Get the current location for this user only.
	 * @param minlat float optional Get locations with latitudes larger than this.
	 * @param maxlat float optional Get locations with latitudes smaller than this.
	 * @param minlong float optional Get locations with longitudes larger than this.
	 * @param maxlat float optional Get locations with longitudes larger than this.
	 * @param limit limit optional Default and maximum is 200.
	 * @return An array of location data from the database matching the parameters.
	 * @example limit=5
	 * @example userid=2054
	 * @see setlocation
	 */
	function api_getlocation() {
		send(core_getlocation($_REQUEST));
	}

	/**
	 * @method setlocation
	 *
	 * Set a user's location
	 *
	 * @param lat float required User's latitude in degrees.
	 * @param long float required User's longitude in degrees.
	 * @return true
	 * @example lat=50&long=50
	 * @see getlocation
	 */
	function api_setlocation() {
		$lat = check_arg("lat", "float");
		$long = check_arg("long", "float");
		assert('me()');
		$userid = me()->id();
		handle_errors();

		// store about 10 km of precision (0.1 degree), enough to find a maxxer's city
		// and too little to find their house.
		$sql = "REPLACE INTO maxxer_locations (userid, x, y, mapversion) VALUES( $userid, ROUND($lat, 1), ROUND($long, 1), 'google' )";
		$result = tmbo_query( $sql );
		send(true);
	}

	/**
	 * @method get_preference
	 *
	 * Retrieves the given user preference
	 *
	 * @param key string The preference to retrieve. It may be one of the following:
	 * •&nbsp;<b>hide_nsfw</b> - indicates the user wants to hide content that is not safe for work
	 * •&nbsp;<b>hide_tmbo</b> - indicates the user wants to hide content that might be offensive
	 * •&nbsp;<b>hide_bad</b> - indicates the user wants to hide content that has been deemed by others as "bad"
	 * •&nbsp;<b>sortorder_discussions</b> - sorting for discussions
	 * •&nbsp;<b>sortorder_yearbook</b> - sorting for yearbook
	 * •&nbsp;<b>sortorder_images</b> - sorting for the images tab
	 * •&nbsp;<b>index</b> - type of frontpage, "thumbs" or blank
	 * •&nbsp;<b>thumbnails_in_comments</b> - indicates if the user wants to view thumbnails in comments
 * •&nbsp;<b>hover_link_previews</b> - indicates if the user wants link previews in comments to show on hover
 * •&nbsp;<b>occasions</b> - "0" if the user doesn't want seasonal flourishes like christmas lights (default 1)
	 * •&nbsp;<b>remark_previews</b> - indicates if the user wants the start of each comment in a profile's recent remarks
	 * •&nbsp;<b>collapse_votes</b> - indicates if the user wants each run of comments without text (votes only) collapsed to one row of totals
	 * •&nbsp;<b>collapse_votes_min</b> - how many consecutive comments without text it takes for collapse_votes to collapse them (default 5)
	 * •&nbsp;<b>collapse_threads</b> - indicates if the user wants long threads collapsed to comment_window comments (default 1)
	 * •&nbsp;<b>comment_window</b> - how many comments a link to one comment in a thread shows around it (half before, half after), and how many more "load more" adds, 0 to always show the whole thread (default 100)
	 * •&nbsp;<b>thumbnail_size</b> - size of the thumbnails in thumbnail views, "large" (default) or "small"
	 * •&nbsp;<b>favorites_public</b> - "1" if the user lets everyone see their favorites. Read only here: only the settings page sets it
	 * •&nbsp;<b>ipickup</b> - pickup id for images
	 * •&nbsp;<b>tpickup</b> - pickup id for topics (no web interface implemented)
	 * •&nbsp;<b>apickup</b> - pickup id for audio
	 * •&nbsp;<b>ypickup</b> - pickup id for yearbook (no web interface implemented)
	 * •&nbsp;<b>key_good</b> - key(s) for "vote good"
	 * •&nbsp;<b>key_bad</b> - key(s) for "vote bad"
	 * •&nbsp;<b>key_next</b> - key(s) for "go to the next post in the stream"
	 * •&nbsp;<b>key_prev</b> - key(s) for "go to the previous post in the stream"
	 * •&nbsp;<b>key_index</b> - key(s) for "go to the index"
	 * •&nbsp;<b>key_comments</b> - key(s) for "go to the comments for this upload"
	 * •&nbsp;<b>key_quick</b> - key(s) for "open the quick reply window"
	 * •&nbsp;<b>key_escape</b> - key(s) for "close modal dialogues"
	 * •&nbsp;<b>key_random</b> - key(s) for "random image jump"
	 * •&nbsp;<b>key_subscribe</b> - key(s) for "subscription toggle"
	 * •&nbsp;<b>key_favorite</b> - key(s) for "favorite toggle"
	 * @return The value of the preference (may be null)
	 * @example key=ipickup
	 * @see set_preference
	 */
	function api_get_preference() {
		require_once('offensive/data/preferences.inc');
		$pref_key = check_arg('key', 'string', null, true, $prefnames);
		handle_errors();
		send(me()->getPref($pref_key));
	}

	/**
	 * @method set_preference
	 *
	 * Set the given user preference
	 *
	 * @param key string The preference to set. It may be one of the following:
	 * •&nbsp;<b>hide_nsfw</b> - indicates the user wants to hide content that is not safe for work
	 * •&nbsp;<b>hide_tmbo</b> - indicates the user wants to hide content that might be offensive
	 * •&nbsp;<b>hide_bad</b> - indicates the user wants to hide content that has been deemed by others as "bad"
	 * •&nbsp;<b>sortorder_discussions</b> - sorting for discussions
	 * •&nbsp;<b>sortorder_yearbook</b> - sorting for yearbook
	 * •&nbsp;<b>sortorder_images</b> - sorting for the images tab
	 * •&nbsp;<b>index</b> - type of frontpage, "thumbs" or blank
	 * •&nbsp;<b>thumbnails_in_comments</b> - indicates if the user wants to view thumbnails in comments
 * •&nbsp;<b>hover_link_previews</b> - indicates if the user wants link previews in comments to show on hover
 * •&nbsp;<b>occasions</b> - "0" if the user doesn't want seasonal flourishes like christmas lights (default 1)
	 * •&nbsp;<b>remark_previews</b> - indicates if the user wants the start of each comment in a profile's recent remarks
	 * •&nbsp;<b>collapse_votes</b> - indicates if the user wants each run of comments without text (votes only) collapsed to one row of totals
	 * •&nbsp;<b>collapse_votes_min</b> - how many consecutive comments without text it takes for collapse_votes to collapse them (default 5)
	 * •&nbsp;<b>collapse_threads</b> - indicates if the user wants long threads collapsed to comment_window comments (default 1)
	 * •&nbsp;<b>comment_window</b> - how many comments a link to one comment in a thread shows around it (half before, half after), and how many more "load more" adds, 0 to always show the whole thread (default 100)
	 * •&nbsp;<b>thumbnail_size</b> - size of the thumbnails in thumbnail views, "large" (default) or "small"
	 * •&nbsp;<b>ipickup</b> - pickup id for images
	 * •&nbsp;<b>tpickup</b> - pickup id for topics (no web interface implemented)
	 * •&nbsp;<b>apickup</b> - pickup id for audio
	 * •&nbsp;<b>ypickup</b> - pickup id for yearbook (no web interface implemented)
	 * •&nbsp;<b>key_good</b> - key(s) for "vote good"
	 * •&nbsp;<b>key_bad</b> - key(s) for "vote bad"
	 * •&nbsp;<b>key_next</b> - key(s) for "go to the next post in the stream"
	 * •&nbsp;<b>key_prev</b> - key(s) for "go to the previous post in the stream"
	 * •&nbsp;<b>key_index</b> - key(s) for "go to the index"
	 * •&nbsp;<b>key_comments</b> - key(s) for "go to the comments for this upload"
	 * •&nbsp;<b>key_quick</b> - key(s) for "open the quick reply window"
	 * •&nbsp;<b>key_escape</b> - key(s) for "close modal dialogues"
	 * •&nbsp;<b>key_random</b> - key(s) for "random image jump"
	 * •&nbsp;<b>key_subscribe</b> - key(s) for "subscription toggle"
	 * •&nbsp;<b>key_favorite</b> - key(s) for "favorite toggle"
	 * @param value string The value to set. Leave blank to unset the preference.
	 * @return true
	 * @example key=ipickup&value=12345
	 * @see get_preference
	 */
	function api_set_preference() {
		require_once('offensive/data/preferences.inc');
		// a GET can set these, so not a privacy choice (see setPref.php)
		$pref_key = check_arg('key', 'string', null, true, array_values(array_diff($prefnames, array("favorites_public"))));
		$pref_value = check_arg('value', 'string', null, true);
		handle_errors();
		me()->setPref($pref_key, $pref_value);
		send(true);
	}

	/**
	 * @method unreadcomments
	 *
	 * Get a list of unchecked activity on subscribed threads.
	 *
	 * @param sort string optional {"comment_desc", "comment_asc", "file_asc", "file_desc"} Default:"file_asc" Sort order of results.
	 * @param limit limit optional Default and maximum is 200.
	 * @return Array of Comment objects containing the oldest unread comment for each thread with unread comments.
	 * @example limit=3&sort=file_asc
	 * @see getcomments
	 * @see subscribe
	 * @see resetsubscription
	 */
	function api_unreadcomments() {
		send(core_unreadcomments($_REQUEST));
	}

	/**
	 * @method subscribe
	 *
	 * (Un)Subscribe to new posts in a thread.
	 *
	 * @param threadid integer required Thread you're adding/removing from your subscriptions.
	 * @param subscribe integer required {"1", "0"} 0 -> unsubscribe, 1 -> subscribe.
	 * @return unsubscribe always returns true. subscribing returns false if thread does not exist.
	 * @example threadid=211604&subscribe=1
	 * @see resetsubscription
	 * @see unreadcomments
	 */
	function api_subscribe() {
		$threadid = check_arg("threadid", "integer");
		$subscribe = check_arg("subscribe", "integer", null, array("1", "0"));
		handle_errors();

		$upload = new Upload($threadid);

		if($subscribe == 0) {
			send($upload->unsubscribe());
			return;
		}
		send($upload->subscribe());
	}

	/**
	 * @method resetsubscription
	 *
	 * Reset your subscription to a thread. New posts made to the thread after this call will cause the subscription to become active again.
	 *
	 * @param threadid integer required Reset the subscription to this thread.
	 * @return true if reset, false if no subscription or upload does not exist.
	 * @example threadid=309779
	 * @see subscribe
	 * @see unreadcomments
	 */
	function api_resetsubscription() {
		$threadid = check_arg("threadid", "integer");
		handle_errors();

		send(id(new Upload($threadid))->clearSubscription());
	}

?>

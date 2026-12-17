<?php
	// XXX: check that we actually need all these
	require_once( 'offensive/assets/header.inc' );
	require_once( "offensive/assets/activationFunctions.inc" );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/functions.inc");
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/argvalidation.inc");
	
	function uploadsql() {
		$subscribed = me()
		              ? "("."SELECT COUNT(*) FROM offensive_subscriptions 
		                     WHERE fileid = up.id AND userid = ".me()->id().")"
		              : "NULL";
		
		return "SELECT up.*,
		               $subscribed as subscribed,
			             ca.good as goods,
			             ca.bad as bads,
			             ca.tmbo as tmbos,
			             ca.repost as tiars,
			             ca.comments,
			             ca.timestamp as last_active,
			             ca.last_comment,
			             IF(up.type = 'topic',
			                (SELECT lu.username FROM offensive_comments lc, users lu
			                 WHERE lc.fileid = up.id AND lu.userid = lc.userid
			                 ORDER BY lc.id DESC LIMIT 1),
			                NULL) as last_commenter,
			             IF(up.type = 'topic',
			                (SELECT MAX(lc.id) FROM offensive_comments lc WHERE lc.fileid = up.id),
			                NULL) as last_comment_id,
			             u.username as user_username,
			             u.account_status as user_account_status
		        FROM offensive_uploads up, offensive_count_cache ca, users u
		        WHERE ca.threadid = up.id AND up.userid = u.userid AND up.status = 'normal'";
	}
	
	function commentsql() {
	 	return "SELECT com.*, ".Comment::editAgeColumns("com").",
	                 u.username as user_username, u.account_status as user_account_status, u.userid as user_userid,
	                 up.userid as upload_userid, up.id as upload_id, up.filename as upload_filename,
	                 up.timestamp as upload_timestamp, up.nsfw as upload_nsfw, up.tmbo as upload_tmbo,
	                 up.type as upload_type, up.status as upload_status
	          FROM offensive_comments com, users u, offensive_uploads up
	          WHERE com.userid = u.userid AND up.id = com.fileid";
	}
	
/**
	common functions
**/
	function updateCommentCount($fileid, $good, $bad, $repost, $tmbo, $comment) {
		$good = $good ? 1 : 0;
		$bad = $bad ? 1 : 0;
		$repost = $repost ? 1 : 0;
		$tmbo = $tmbo ? 1 : 0;
		$comment = $comment ? 1 : 0;
	
		// last_comment is the newest comment with text: a vote alone doesn't move it
		$last = $comment ? "NOW()" : "NULL";
		$sql = "INSERT INTO offensive_count_cache ( threadid, good, bad, repost, tmbo, comments, last_comment )
					VALUES ( $fileid, $good, $bad, $repost, $tmbo, $comment, $last )
					ON DUPLICATE KEY UPDATE
							good = good + $good,
							bad = bad + $bad,
							repost = repost + $repost,
							tmbo = tmbo + $tmbo,
							comments = comments + $comment,
							last_comment = IFNULL($last, last_comment)";
		tmbo_query( $sql );
	}

/**
	core functions
**/	
	global $types;
	$types = array("image", "topic", "avatar", "audio");

	function core_getuploads($args) {
		global $types;
		
		if(!is_array($args)) {
			throw new Exception("args is not an array", 500);
		}

		$type =   check_arg("type",   "string",  $args, false, $types);
		$userid = check_arg("userid", "integer", $args, false);
		$after =  check_arg("after",  "date",    $args, false);
		$before = check_arg("before", "date",    $args, false);
		$max =    check_arg("max",    "integer", $args, false);
		$since =  check_arg("since",  "integer", $args, false);
		$sort =   check_arg("sort",   "string",  $args, false, array("date_desc", "date_asc", "votes_asc", "votes_desc", "comments_asc", "comments_desc", "activity_asc", "activity_desc", "commented_desc", "favorites_desc"));
		$limit =  check_arg("limit",  "limit",   $args, false);
		$p =      check_arg("p",      "integer", $args, false);
		$nsfw =   check_arg("nsfw",   "integer", $args, false, array(0,1));
		$tmbo =   check_arg("tmbo",   "integer", $args, false, array(0,1));
		handle_errors();
		
		// sort order needs to always be set, even if only to default.
		if($sort === false) $sort = "date_desc";
		
		$sql = uploadsql();
		
		if($type !== false) {
			$sql .= " AND up.type = '$type'";
		}
		if($userid !== false) {
			$sql .= " AND up.userid = $userid";
		}
		if($after !== false) {
			$sql .= " AND up.timestamp > '$after'";
		}
		if($before !== false) {
			$sql .= " AND up.timestamp < '$before'";
		}
		if($max !== false) {
			$sql .= " AND up.id <= $max";
		}
		if($since !== false) {
			$sql .= " AND up.id > $since";
		}
		if($nsfw !== false) {
			if($nsfw) {
				$sql .= " AND up.nsfw = 1";
			} else {
				$sql .= " AND up.nsfw = 0";
			}
		}
		if($tmbo !== false) {
			if($tmbo) {
				$sql .= " AND up.tmbo = 1";
			} else {
				$sql .= " AND up.tmbo = 0";
			}
		}
		switch($sort) {
			// XXX: date orders have two order clauses because...  well because otherwise the query takes half a minute, even with the correct indices explicitly in the query D:
			case "date_desc":
				$sql .= " ORDER BY up.timestamp DESC, 
						  up.id DESC";
				// make the common case fast
				$sql = str_replace("offensive_uploads up", "offensive_uploads up USE KEY (t_t_id)", $sql);
				$sql = str_replace("users u", "users u USE KEY (PRIMARY)", $sql);
				break;
			case "date_asc":
				$sql .= " ORDER BY up.timestamp ASC, 
						  up.id ASC";
				// force the correct index usage
				// $sql = str_replace("offensive_uploads up", "offensive_uploads up USE KEY (t_t_id)", $sql);
				// $sql = str_replace("users u", "users u USE KEY (PRIMARY)", $sql);
				break;
			// count_cache sorts tie-break on ca.id so LIMIT paging doesn't skip or repeat rows.
			// ca.id rather than up.id: InnoDB secondary keys end in the primary key, so the forced index still covers the order.
			case "votes_asc":
				$sql .= " ORDER BY ca.good ASC, ca.id ASC";
				// force the correct index usage
				$sql = $after ? str_replace("offensive_uploads up", "offensive_uploads up USE KEY (t_t_id)", $sql)
				              : str_replace("offensive_uploads up", "offensive_uploads up USE KEY (status_type_id)", $sql);
				$sql = $after ? $sql : str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (good)", $sql);
				$sql = str_replace("users u", "users u USE KEY (PRIMARY)", $sql);
				break;
			case "votes_desc":
				$sql .= " ORDER BY ca.good DESC, ca.id DESC";
				// force the correct index usage
				$sql = $after ? str_replace("offensive_uploads up", "offensive_uploads up USE KEY (t_t_id)", $sql)
				              : str_replace("offensive_uploads up", "offensive_uploads up USE KEY (status_type_id)", $sql);
				$sql = $after ? $sql : str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (good)", $sql);
				$sql = str_replace("users u", "users u USE KEY (PRIMARY)", $sql);
				break;
			// these sorting options are slow due to insufficient indices.  average query time over 1s.  luckily they are uncommon.
			case "comments_asc":
				$sql .= " ORDER BY ca.comments ASC, ca.id ASC";
				$sql = str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (ca_comments)", $sql);
				break;
			case "comments_desc":
				$sql .= " ORDER BY ca.comments DESC, ca.id DESC";
				$sql = str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (ca_comments)", $sql);
				break;
			case "activity_asc":
				$sql .= " ORDER BY ca.timestamp ASC, ca.id ASC";
				$sql = str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (ca_timestamp)", $sql);
				break;
			case "activity_desc":
				$sql .= " ORDER BY ca.timestamp DESC, ca.id DESC";
				$sql = str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (ca_timestamp)", $sql);
				break;
			// by the newest comment with text. uploads with none are left out.
			case "commented_desc":
				$sql .= " AND ca.last_comment IS NOT NULL ORDER BY ca.last_comment DESC, ca.id DESC";
				$sql = str_replace("offensive_count_cache ca", "offensive_count_cache ca USE KEY (ca_last_comment)", $sql);
				break;
			// by how many users favorited it (private lists count too; no one
			// is named). uploads no one favorited are left out. favorites are
			// few next to uploads, so counting them all, from the fileid key,
			// is cheap, and the uploads are found from the counts.
			case "favorites_desc":
				$sql = str_replace("FROM offensive_uploads up,",
				                   "FROM (SELECT fileid, COUNT(*) AS favorites FROM offensive_favorites GROUP BY fileid) fc
				                    JOIN offensive_uploads up ON up.id = fc.fileid,", $sql);
				// the count, for the lists to show (Upload::favoriteCount())
				$sql = preg_replace('/^\s*SELECT up\.\*,/', "SELECT up.*, fc.favorites,", $sql, 1);
				$sql .= " ORDER BY fc.favorites DESC, up.id DESC";
				break;
			default:
				throw new Exception("unsupported/impossible sort order: $sort", 400);
				exit;
		}

        global $numPerPage;
        if(!isset($numPerPage)) {
            $numPerPage = 100;
        }
        if(!array_key_exists('limit', $args)) {
            $limit = "$numPerPage";
        }
				if($p !== false) {
					$start = $p * $numPerPage;
					$limit = "$start, $numPerPage";
        }

		$sql .= " LIMIT $limit";

		$result = tmbo_query($sql);
		$ret = array();
		while($row = mysqli_fetch_assoc($result)) {
			$upload = new Upload($row);
			if(!$upload->squelched()) {
				$ret[] = $upload;
			}
		}
		
		unset($result, $sql);
		
		return $ret;
	}
	
	function core_getupload($id) {
		$args = array("id" => $id);
		$id =   check_arg("id", "integer", $args);
		handle_errors();
		
		static $done = array();
		if(in_array($id, $done)) {
			return new Upload($id);
		}
		
		$upload = new Upload($id);
		
		$sql = uploadsql()." AND up.id = $id";
		$result = tmbo_query($sql);
		if(mysqli_num_rows($result) == 0) {
			if(!$upload->exists()) {
				throw new Exception("that upload doesn't exist", 404);
			} else {
				updateCommentCount($id, 0, 0, 0, 0, 0);
			}
		} else {
			assert('mysqli_num_rows($result) == 1');
			$upload = new Upload(mysqli_fetch_assoc($result));
		}
		
		
		if($upload->squelched()) {
			throw new Exception("you have squelched that user", 403);
		}
		
		$done[] = $upload->id();
		
		return $upload;
	}

	function core_getyearbook($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}
		
		$userid = check_arg("userid", "integer", $args, false);
		$limit =  check_arg("limit",  "limit",   $args, false);
		$sort =   check_arg("sort",   "string",  $args, false, array("date_desc", "date_asc", "uname_asc", "uname_desc"));
		$p =      check_arg("p", "integer", $args, false);
		handle_errors();
		
		$sql = uploadsql()." AND up.type = 'avatar' 
		                     AND up.id = (SELECT MAX( up.id) FROM offensive_uploads up 
		                                  WHERE type='avatar' AND userid=u.userid)";
		
		if($userid !== false) {
			if(me()->squelched($userid)) {
				throw new Exception("you have squelched that user", 403);
			}
			
			$sql .= " AND u.userid = $userid";
			$result = tmbo_query($sql);
			if(mysqli_num_rows($result) == 0) {
				throw new Exception("that user has no yearbook photo", 404);
			}
			
			return new Upload(mysqli_fetch_assoc($result));
		}
		
		// the people who've been around in the last year (users.timestamp is
		// when they last visited), however old their photo, like the map.
		// those in memoriam stay
		$sql .= " AND u.account_status != 'locked'
		          AND (u.timestamp > DATE_SUB(NOW(), INTERVAL 12 MONTH) OR u.account_status = 'memoriam')";
		
		switch($sort) {
			case "date_desc":
				$sql .= " ORDER BY up.id DESC";
				break;
			case "date_asc":
				$sql .= " ORDER BY up.id ASC";
				break;
			case "uname_asc":
				$sql .= " ORDER BY u.username ASC";
				break;
			case "uname_desc":
				$sql .= " ORDER BY u.username DESC";
				break;
			case false:
				break;
			default:
				throw new Exception("ASSERT: impossible order!");
				exit;
		}
		
		$numPerPage = 100;
		if($p !== false && $p > 0) {
			$start = $p * $numPerPage;
			$limit = "$start, $numPerPage";
		}
		
		$sql .= " LIMIT $limit";
        
		$result = tmbo_query($sql);
        
		$ret = array();
        
		if(mysqli_num_rows($result) == 0)
			return $ret;
		
		while($row = mysqli_fetch_assoc($result)) {
			$upload = new Upload($row);
			if(!$upload->squelched()) {
				$ret[] = $upload;
			}
		}
		
		return $ret;
	}

	function core_getcomments($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}
		
		$votefilter = check_arg("votefilter", "string", $args, false);
		$userfilter = check_arg("userfilter", "integer", $args, false);
		$after = check_arg("after", "date", $args, false);
		$before = check_arg("before", "date", $args, false);
		$idmin = check_arg("idmin", "integer", $args, false);
		$idmax = check_arg("idmax", "integer", $args, false);
		$id = check_arg("id", "integer", $args, false);
		$threadmin = check_arg("threadmin", "integer", $args, false);
		$threadmax = check_arg("threadmax", "integer", $args, false);
		$thread = check_arg("thread", "integer", $args, false);
		$sort = check_arg("sort", "string", $args, false, array("date_desc", "date_asc"));
		$limit = check_arg("limit", "limit", $args, false);
		$userid = check_arg("userid", "integer", $args, false);
		handle_errors();
		
		$sql = commentsql();
		
		if(strpos($votefilter, "+") !== false) {
			$sql .= " AND com.vote = 'this is good'";
		}
		if(strpos($votefilter, "-") !== false) {
			$sql .= " AND com.vote = 'this is bad'";
		}
		if(strpos($votefilter, "0") !== false) {
			$sql .= " AND com.vote = ''";
		}
		if(strpos($votefilter, "x") !== false) {
			$sql .= " AND com.offensive = 1";
		}
		if(strpos($votefilter, "r") !== false) {
			$sql .= " AND com.repost = 1";
		}
		if(strpos($votefilter, "c") !== false) {
			$sql .= " AND com.comment != ''";
		}
		
		if($userfilter !== false) {
			// XXX: deprecate
			$sql .= " AND com.userid = $userfilter";
		}
		if($after !== false) {
			$sql .= " AND com.timestamp > '$after'";
		}
		if($before !== false) {
			$sql .= " AND com.timestamp < '$before'";
		}
		if($idmin !== false) {
			$sql .= " AND com.id >= $idmin";
		}
		if($idmax !== false) {
			$sql .= " AND com.id <= $idmax";
		}
		if($id !== false) {
			$sql .= " AND com.id = $id";
		}
		if($threadmin !== false) {
			$sql .= " AND com.fileid >= $threadmin";
		}
		if($threadmax !== false) {
			$sql .= " AND com.fileid <= $threadmax";
		}
		if($thread !== false) {
			$sql .= " AND com.fileid = $thread";
		}
		if($userid !== false) {
			$sql .= " AND com.userid = $userid";
		}
		
		if($sort !== false) {
			switch($sort) {
				case "date_desc":
					$sql .= " ORDER BY id DESC";
					break;
				case "date_asc":
					$sql .= " ORDER BY id ASC";
					break;
				default:
					throw new Exception("ASSERT: impossible order!");
					exit;
			}
		}
		
		$sql .= " LIMIT $limit";
		
		$result = tmbo_query($sql);
		
		$ret = array();
		
		while($row = mysqli_fetch_assoc($result)) {
			$ret[] = new Comment($row);
		}
		
		return $ret;
	}
	
	function core_getcomment($id) {
		$singleton = false;
		if(!is_array($id)) {
			$singleton = true;
			$id = array("id" => $id);
		}
		
		foreach($id as $key => $arg) {
			check_arg($key, "integer", $id);
		}
		handle_errors();

		$sql = commentsql();

		if(count($id) == 1) {
			$sql .= " AND com.id = ".$id[0];
		} else {
			$sql .= " AND ( com.id = ".$id[0];
			for($i = 1; $i < count($id); $i++) {
				$sql .= " OR com.id = ".$id[$i];
			}
			$sql .= ")";
		}

		$result = tmbo_query($sql);
		if(mysqli_num_rows($result) == 0 && $singleton) {
			throw new Exception("that comment doesn't exist", 404);
		}

		$ret = array();
		while($row = mysqli_fetch_assoc($result)) {
			$ret[] = new Comment($row);
		}
		if($singleton) {
			assert('count($ret) == 1');
		}

		return $singleton ? array_pop($ret) : $ret;
	}

	function core_postcomment($args) {

		global $link;
		$fileid = check_arg("fileid", "integer", $args);
		$comment = check_arg("comment", "string", $args, false);
		$vote = check_arg("vote", "string", $args, false, array("this is good", "this is bad", "novote"));
		$offensive = check_arg("offensive", "integer", $args, false, array("1", "0"));
		$repost = check_arg("repost", "integer", $args, false, array("1", "0"));
		$subscribe = check_arg("subscribe", "integer", $args, false, array("1", "0"));
		handle_errors();
		
		if(TMBO::readonly()) return false;
		
		$upload = new Upload($fileid);
		if(!$upload->exists()) return false; // error

		$userid = me() ? me()->id() : null;
		if($userid == null) return false; // error
		
		if($vote == "novote") $vote = "";
		if($comment === false) $comment = "";
		if($vote === false) $vote = "";
		if($offensive === false) $offensive = 0;
		if($repost === false) $repost = 0;
		
		// if no comment, vote, offensive, or repost, then why are you here?
		if(!($comment || $vote || $offensive || $repost || $subscribe)) {
			return false;
		}

		$comment = trim($comment);

		// prevent double-votes, self-voting, and disallowed things
		if(!$upload->canVote()) {
			$vote = "";
			$repost = 0;
			$offensive = 0;
		}
		if(!$upload->canComment()) {
			$comment = "";
		}

		// sometimes, subscribe the commenter.
		if($comment || $vote == "this is bad" || $subscribe) {
			$upload->subscribe();
		}

		if(!$upload->canComment()) {
			return false; // error
		}

		// prevent empty comments from being inserted
		if(!($comment || $vote || $offensive || $repost)) {
			return false; // error
		}

		// prevent doubleposts, but only content doubleposts within 30 seconds
		$sql = "SELECT id, fileid, timestamp, comment, NOW() as curtime 
		        FROM offensive_comments 
		        WHERE userid = $userid ORDER BY timestamp DESC LIMIT 1";
		$res = tmbo_query($sql);
		$row = mysqli_fetch_assoc($res);
		if($row['fileid'] == $fileid &&
		   $row['comment'] == $comment && 
		   $comment != "" &&
		   strtotime($row['curtime']) - strtotime($row['timestamp']) < 60) {
			trigger_error("caught doublepost", E_USER_NOTICE);
			return false; // error
		}

		// sanitize the comment
		if($comment) {
			// escape it for sql if the comment is not empty
			$comment = sqlEscape($comment);
		}

		// update the offensive_count_cache
		$good_count = ($vote == "this is good") ? 1 : 0;
		$bad_count = ($vote == "this is bad") ? 1 : 0;
		$comment_count = (strlen( $comment ) > 0 ? 1 : 0 );
		if(!$repost) $repost = 0;
		if(!$offensive) $offensive = 0;
		updateCommentCount($fileid, $good_count, $bad_count, $repost, $offensive, $comment_count);

		// add the comment to the database
		$vote_sql = $vote ? "'$vote'" : "NULL";
		$sql = "INSERT INTO offensive_comments ( userid, fileid, comment, vote, offensive, repost, user_ip )
		        VALUES ( $userid, $fileid, '$comment', $vote_sql, $offensive, $repost, '".sqlEscape($_SERVER['REMOTE_ADDR'])."')";
		tmbo_query($sql);
		$commentid = mysqli_insert_id($link);

		if($comment) {
			// update subscriptions
			$upload->updateSubscriptions($commentid);
			// the commenter doesn't need their subscription updated
			$upload->clearSubscription();
		}

		$ret = new Comment($commentid);
		if($comment) {
			$ret->recordMentions();
		}
		publishChange("comment", $ret->channels(), $ret->api_data(true));
		return $ret;
	}
	
	/*
	 * comment editing (offensive/assets/commentEdit.inc has the rules, and
	 * DEPLOYING the settings). an edit keeps the text it replaces in
	 * offensive_comment_revisions. offensive_comments.timestamp changes on
	 * any UPDATE unless it's set to itself, and threads are sorted by it, so
	 * every UPDATE here sets timestamp = timestamp.
	 */

	// the row of comment $id, with edit_age and edit_since_saved, if the
	// viewer may edit it; throws otherwise. whether the edit window is still
	// open is up to the caller.
	function editableCommentRow($id) {
		if(commentEditWindow() == 0) {
			throw new Exception("comments can't be edited", 403);
		}
		if(!me()) {
			throw new Exception("you're not logged in", 401);
		}
		$result = tmbo_query("SELECT *, ".Comment::editAgeColumns("offensive_comments")."
		                      FROM offensive_comments WHERE id = ".(int)$id);
		$row = mysqli_fetch_assoc($result);
		if(!$row) {
			throw new Exception("that comment doesn't exist", 404);
		}
		if($row["userid"] != me()->id()) {
			throw new Exception("that's not your comment", 403);
		}
		// a comment with no text can still have its vote changed. a tmbo or
		// repost flag alone has nothing to edit.
		if($row["comment"] === "" && $row["vote"] === null) {
			throw new Exception("there's no comment to edit", 403);
		}
		$upload = new Upload((int)$row["fileid"]);
		if(!$upload->exists() || !$upload->canComment()) {
			throw new Exception("you can't comment there", 403);
		}
		return $row;
	}

	/*
	 * opens the viewer's comment $args["id"] for editing: starts an edit
	 * session, which lets a save through after the window closes. returns
	 * array(id, revision, comment (raw text), seconds (left in the session)).
	 * throws 403 once the window has closed.
	 */
	function core_begineditcomment($args) {
		$id = check_arg("id", "integer", $args);
		handle_errors();

		if(TMBO::readonly()) {
			throw new Exception("the site is read-only right now", 503);
		}

		$row = editableCommentRow($id);
		$left = commentEditSecondsLeft($row["edit_age"], $row["edit_since_saved"]);
		$seconds = commentEditSessionLeft($id, $row["revision"], me()->id());
		// the grace covers a click at the last second. an open session is
		// found again even after the window closed, so a reload or a second
		// tab doesn't lose it, but it isn't stretched.
		if($seconds == 0) {
			$late = commentEditWindow() - (int)$row["edit_since_saved"];
			$max_age = commentEditMaxAge();
			if($max_age > 0) {
				$late = min($late, $max_age - (int)$row["edit_age"]);
			}
			if($left == 0 && $late + COMMENT_EDIT_GRACE <= 0) {
				throw new Exception("it's too late to edit that comment", 403);
			}
			$seconds = commentEditSessionStart($id, $row["revision"], me()->id());
			if($seconds == 0) {
				// no redis: a save still works while the window is open
				$seconds = max($left, 1);
			}
		}

		return array("id" => (int)$id,
		             "revision" => (int)$row["revision"],
		             "comment" => $row["comment"],
		             "vote" => $row["vote"],
		             "seconds" => (int)$seconds);
	}

	/*
	 * replaces the text of the viewer's comment $args["id"] with
	 * $args["comment"], and its vote with $args["vote"] ("this is good",
	 * "this is bad" or "novote"). either can be left out to keep it. a vote
	 * can be switched, or dropped from a comment with text, but not added to
	 * a comment without one: that would be voting, which has its own rules
	 * (User::canVote()). a comment without text stays without.
	 * $args["revision"], when given, is the revision the edit was made from:
	 * a comment saved somewhere else since is a 409. returns the comment. the
	 * save goes through while the edit window is open, or while the viewer's
	 * edit session (core_begineditcomment) is.
	 */
	function core_editcomment($args) {
		global $link;
		$id = check_arg("id", "integer", $args);
		$comment = check_arg("comment", "string", $args, false);
		$vote = check_arg("vote", "string", $args, false, array("this is good", "this is bad", "novote"));
		$revision = check_arg("revision", "integer", $args, false);
		handle_errors();

		if(TMBO::readonly()) {
			throw new Exception("the site is read-only right now", 503);
		}

		$row = editableCommentRow($id);
		$current = (int)$row["revision"];
		if($revision !== false && (int)$revision != $current) {
			throw new Exception("that comment was edited somewhere else", 409);
		}

		if($comment === false) {
			$comment = $row["comment"];
		}
		$comment = trim($comment);
		if($row["comment"] === "" && $comment !== "") {
			throw new Exception("a vote can't get text by editing. post a comment instead", 400);
		}
		if($row["comment"] !== "" && $comment === "") {
			throw new Exception("an edit can't empty a comment", 400);
		}

		$old_vote = $row["vote"];
		$new_vote = $vote === false ? $old_vote : ($vote === "novote" ? null : $vote);
		if($old_vote === null && $new_vote !== null) {
			throw new Exception("an edit can't add a vote", 400);
		}
		if($comment === "" && $new_vote === null) {
			throw new Exception("a vote with no comment can be switched, not taken back", 400);
		}

		if($comment === $row["comment"] && $new_vote === $old_vote) {
			return new Comment((int)$id);
		}

		// the window first: it needs no redis. past the cap on starting an
		// edit, only a session opened before it lets a save through, so
		// saving straight away can't chain edits past the cap either.
		$max_age = commentEditMaxAge();
		$in_window = (int)$row["edit_since_saved"] <= commentEditWindow() &&
		             ($max_age == 0 || (int)$row["edit_age"] <= $max_age);
		if(!$in_window && commentEditSessionLeft($id, $current, me()->id()) == 0) {
			throw new Exception("it's too late to edit that comment", 403);
		}

		$id = (int)$id;
		$userid = (int)me()->id();
		// the text being replaced. if this save then loses, the row is at the
		// current revision or later and history() never shows it; the save
		// that won rewrites it with what it replaced.
		// the vote too, as "none" for no vote (NULL is a row from before votes
		// could change: the same vote as the next version)
		$old_vote_sql = $old_vote === null ? "'none'" : "'".sqlEscape($old_vote)."'";
		tmbo_query("INSERT INTO offensive_comment_revisions (commentid, revision, comment, vote, created, user_ip)
		            VALUES ($id, $current, '".sqlEscape($row["comment"])."', $old_vote_sql,
		                    '".sqlEscape($row["edited_at"] ? $row["edited_at"] : $row["timestamp"])."',
		                    ".($row["user_ip"] === null ? "NULL" : "'".sqlEscape($row["user_ip"])."'").")
		            ON DUPLICATE KEY UPDATE comment = VALUES(comment), vote = VALUES(vote),
		                                    created = VALUES(created), user_ip = VALUES(user_ip)");

		// revision = $current makes two saves of the same revision a race the
		// database decides. a save allowed by the window checks it again, in
		// case it closed in between.
		$new_vote_sql = $new_vote === null ? "NULL" : "'".sqlEscape($new_vote)."'";
		$sql = "UPDATE offensive_comments
		        SET comment = '".sqlEscape($comment)."', vote = $new_vote_sql,
		            revision = revision + 1, edited_at = NOW(),
		            user_ip = '".sqlEscape($_SERVER['REMOTE_ADDR'])."', timestamp = timestamp
		        WHERE id = $id AND userid = $userid AND revision = $current";
		if($in_window) {
			$sql .= " AND COALESCE(edited_at, timestamp) >= NOW() - INTERVAL ".commentEditWindow()." SECOND";
			if($max_age > 0) {
				$sql .= " AND timestamp >= NOW() - INTERVAL $max_age SECOND";
			}
		}
		// a changed vote changes the thread's counts with it, or neither
		$vote_changed = $new_vote !== $old_vote;
		if($vote_changed) {
			tmbo_query("START TRANSACTION");
		}
		tmbo_query($sql);
		$saved = mysqli_affected_rows($link) > 0;
		if($vote_changed) {
			if($saved) {
				// unsigned: never below 0, even if the counts were off
				$count = function($column, $vote) use ($old_vote, $new_vote) {
					if($old_vote === $vote) return "$column = IF($column > 0, $column - 1, 0)";
					if($new_vote === $vote) return "$column = $column + 1";
					return "$column = $column";
				};
				tmbo_query("UPDATE offensive_count_cache
				            SET ".$count("good", "this is good").", ".$count("bad", "this is bad")."
				            WHERE threadid = ".(int)$row["fileid"]);
				tmbo_query("COMMIT");
			} else {
				tmbo_query("ROLLBACK");
			}
		}
		if(!$saved) {
			$now = tmbo_query("SELECT revision FROM offensive_comments WHERE id = $id");
			$now = mysqli_fetch_assoc($now);
			if($now && (int)$now["revision"] != $current) {
				throw new Exception("that comment was edited somewhere else", 409);
			}
			throw new Exception("it's too late to edit that comment", 403);
		}

		commentEditSessionEnd($id, $current);
		Comment::forget($id);
		$ret = new Comment($id);
		if($comment !== $row["comment"]) {
			$ret->updateMentions($row["comment"]);
		}
		publishChange("commentedit", $ret->channels(), $ret->api_data(true));
		return $ret;
	}

	/*
	 * the text and vote of comment $args["id"] over time, oldest first, each
	 * as array(revision, timestamp, comment, vote, html, diff). vote is null
	 * for none. html starts with the vote. diff is what that
	 * version changed from the one before it, as html (null for the
	 * first). the last is the current text. a squelched commenter's history is one "[ squelched ]" entry.
	 */
	function core_getcommentrevisions($args) {
		$id = check_arg("id", "integer", $args);
		handle_errors();

		$comment = new Comment((int)$id);
		if(!$comment->exists()) {
			throw new Exception("that comment doesn't exist", 404);
		}

		if($comment->squelched()) {
			return array(array("revision" => $comment->revision(),
			                   "timestamp" => $comment->modified(),
			                   "comment" => $comment->text(),
			                   "html" => $comment->HTMLcomment()));
		}

		$ret = array();
		$previous = null;
		$previous_vote = null;
		foreach($comment->history() as $version) {
			$html = Comment::formatHTML($version["comment"], $comment->id());
			// what this version changed from the one before it
			$diff = $previous === null ? null : Comment::diffHTML($previous, $version["comment"]);
			if($comment->blocked()) {
				$html = "<span class='blocked'>$html</span>";
				if($diff !== null) $diff = "<span class='blocked'>$diff</span>";
			}
			// the vote above the text, and in the diff what it was before
			$vote = Comment::voteHTML($version["vote"]);
			if($vote !== "") {
				$html = "<div>$vote</div>$html";
			}
			if($diff !== null) {
				if($version["vote"] === $previous_vote) {
					$changed = $vote;
				} else {
					$was = Comment::voteHTML($previous_vote);
					$changed = trim(($was !== "" ? "<del>$was</del> " : "").($vote !== "" ? "<ins>$vote</ins>" : ""));
				}
				if($changed !== "") {
					$diff = "<div>$changed</div>$diff";
				}
			}
			$version["html"] = $html;
			$version["diff"] = $diff;
			$previous = $version["comment"];
			$previous_vote = $version["vote"];
			$ret[] = $version;
		}
		return $ret;
	}

	// XXX: unimplemented
	function core_posttopic($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}
			
		$title = check_arg("title", "string", $args);
		$comment = check_arg("comment", "string", $args, false);
		handle_errors();
		
		// XXX: c'moon :(
		throw new Exception("unimplemented", 404);
	}

	/*
	 * Comment search, through the PostgreSQL index in
	 * offensive/assets/commentSearch.inc. Leaves out the viewer's squelched
	 * users. Throws 400 when the query has nothing to look up, 422 when it
	 * takes too long (a relevance sort of a common word, mostly), and 429
	 * when the viewer already has a search running.
	 */
	function core_searchcomments($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}

		$q = check_arg("q", "string", $args);
		$sort = check_arg("sort", "string", $args, false, ["date_desc", "relevance"]);
		$limit = check_arg("limit", "limit", $args, false);
		handle_errors();

		require_once("offensive/assets/commentSearch.inc");
		$tsquery = commentSearchQuery($q);
		if($tsquery === null) {
			throw new Exception("nothing to search for", 400);
		}

		// A search can hold a PHP worker for COMMENT_SEARCH_TIMEOUT_MS, so one
		// user firing many at once could tie up every worker. One at a time
		// each; the lock expires on its own if this process dies holding it.
		global $redis;
		$lock = me() ? "commentsearch:lock:".me()->id() : null;
		try {
			if($lock && !$redis->set($lock, 1, "EX", 10, "NX")) {
				throw new Exception("you already have a search running", 429);
			}
		} catch(Predis\PredisException $e) {
			$lock = null; // no redis: search anyway, without the lock
		}

		list($offset, $count) = explode(",", $limit);
		$squelched = me() ? me()->squelched_list() : [];
		try {
			$ids = commentSearchIds($tsquery, $sort === "relevance" ? "relevance" : "date_desc",
			                        $offset, $count, $squelched);
		} finally {
			if($lock) {
				try {
					$redis->del($lock);
				} catch(Predis\PredisException $e) {
					// it expires anyway
				}
			}
		}
		if(count($ids) == 0) {
			return [];
		}

		$result = tmbo_query(commentsql()." AND com.id IN (".implode(",", $ids).")");
		$byid = [];
		while($row = mysqli_fetch_assoc($result)) {
			$byid[$row["id"]] = new Comment($row);
		}
		// in search order; a comment whose upload or user is gone drops out
		$ret = [];
		foreach($ids as $id) {
			if(isset($byid[$id])) {
				$ret[] = $byid[$id];
			}
		}
		return $ret;
	}

	function core_searchuser($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}

		$limit = check_arg("limit", "limit", $args, false);
		$q = check_arg("q", "string", $args);
		handle_errors();
		
		$q = sqlEscape($q);
		
		$sql = "SELECT * FROM users WHERE username LIKE '%$q%' LIMIT $limit";
		
		$result = tmbo_query($sql);
		
		$ret = array();
		while($row = mysqli_fetch_assoc($result)) {
			$ret[] = new User($row);
		}
		return $ret;
	}

	function core_searchuploads($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}
					
		$q = check_arg("q", "string", $args);
		$limit = check_arg("limit", "limit", $args, false);
		$type = check_arg("type", "string", $args, false, array("image", "topic", "avatar", "audio"));
		handle_errors();
		
		$sql = uploadsql();
		if($type !== false) {
			$sql .= " AND up.type = '$type'";
		}
		$sql .= " AND up.filename LIKE '%".sqlEscape($q)."%' ORDER BY up.timestamp DESC LIMIT $limit";
		
		$result = tmbo_query($sql);
		
		$ret = array();
		
		while($row = mysqli_fetch_assoc($result)) {
			$upload = new Upload($row);
			if(!$upload->squelched()) {
				$ret[] = $upload;
			}
		}
		
		return $ret;
	}

	function core_unreadcomments($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}

		$sort = check_arg("sort", "string", $args, false, array("comment_desc", "comment_asc", "file_asc", "file_desc"));
		$limit = check_arg("limit", "limit", $args, false);
		handle_errors();

		if($sort === false) $sort = "file_asc";

		$sql = commentsql();

		if(!me()) {
			throw new Exception("must be logged in to use this function", 401);
		}
		$userid = me()->id();

		/* one row per thread with unread subscribed comments or unread
		 * mentions, linking to whichever unread comment is oldest. */
		$unread = "SELECT fileid, MIN(commentid) AS commentid,
		                  MAX(mention) AS unread_mention, MIN(mention) = 0 AS unread_subscribed
		           FROM (SELECT fileid, commentid, 0 AS mention FROM offensive_subscriptions
		                 WHERE userid = $userid AND commentid IS NOT NULL
		                 UNION ALL
		                 SELECT fileid, commentid, 1 AS mention FROM offensive_mentions
		                 WHERE userid = $userid) un
		           GROUP BY fileid";
		$sql = str_replace("SELECT com.*,", "SELECT com.*, sub.unread_mention, sub.unread_subscribed,", $sql);
		$sql = str_replace("FROM offensive_comments com", 
		                   "FROM ($unread) sub, offensive_comments com", $sql);
		$sql .= " AND up.id = sub.fileid AND sub.commentid = com.id ORDER BY ";

		switch($sort) {
			case "comment_desc":
				$sql .= "sub.commentid DESC";
				break;
			case "comment_asc":
				$sql .= "sub.commentid ASC";
				break;
			case "file_desc":
				$sql .= "up.id DESC";
				break;
			case "file_asc":
				$sql .= "up.id ASC";
				break;
			default:
				throw new Exception("ASSERT: impossible order!");
				exit;
		}

		$sql .= " LIMIT $limit";

		$result = tmbo_query($sql);

		$ret = array();

		while($row = mysqli_fetch_assoc($result)) {
			$comment = new Comment($row);
			if($comment->upload()->squelched()) continue;
			// mentioned by someone the viewer squelched after the fact
			if(!$row["unread_subscribed"] && $comment->squelched()) continue;
			$ret[] = $comment;
		}

		return $ret;
	}

	function core_getadmins() {
		$sql = "SELECT * FROM users WHERE account_status = 'admin'";
		$result = tmbo_query($sql);
		$ret = array();
		while($row = mysqli_fetch_assoc($result)) {
			$ret[] = new User($row);
		}
		return $ret;
	}

	function core_createtoken($issuee) {
		if(TMBO::readonly()) return false;
		
		if(!is_string($issuee)) {
			throw new Exception("issuee is not a string");
		}
		
		if($issuee == " tmbo") {
			/*
			 * using new Token() here creates a possible infinite loop if no default
			 * token exists, because the Token class calls back to core_createtoken
			 * to create a token if a default token does not already exist.
			 * 
			 * this method is slightly slower, but it's uncommon to create a new
			 * token for " tmbo", and we want to be paranoid about duplicates for
			 * this special case.
			 */
			$tokens = core_gettokens();
			foreach($tokens as $token) {
				if($token->issued_to() == " tmbo") {
					trigger_error("token already exists for user, using existing token ".$token->tokenid(), E_USER_WARNING);
					return $token;
				}
			}
		}
		
		// a tokenid is a bearer credential on its own (see loginWithToken), so it
		// comes from a CSPRNG.
		do {
			$tokenid = tmbo_random_hex(24);
			$dupcheck = new Token($tokenid);
		} while($dupcheck->exists());
		unset($dupcheck);
		
		$sql = "INSERT INTO tokens (tokenid, userid, issued_to, issue_date) VALUES (\"$tokenid\", ".me()->id().", \"".sqlEscape($issuee)."\", NOW())";
		
		tmbo_query($sql);
		
		$token = new Token($tokenid);
		$token->reset_validity();
		
		return $token;
	}
	
	function core_gettokens() {
		$sql = "SELECT * FROM tokens WHERE userid = ".me()->id();
		$result = tmbo_query($sql);

		$ret = array();

		while($row = mysqli_fetch_assoc($result)) {
			$ret[] = new Token($row);
		}

		return $ret;
	}
	
	function core_destroytoken($token) {
		if(TMBO::readonly()) return false;
		
		if(is_string($token)) {
			$token = new Token($token);
			if(!$token->exists()) {
				throw new Exception("token is not valid", 400);
			}
		}
		
		if(!is_object($token) || $token->exists() == false) {
			throw new Exception("token is not valid", 400);
		}
		if($token->userid() != me()->id()) {
			throw new Exception("that token does not belong to the current user", 403);
		}
		
		$sql = "DELETE FROM tokens WHERE tokenid = \"".$token->id()."\"";
		tmbo_query($sql);
	}

	function core_getlocation($args) {
		if(!is_array($args)) {
			throw new Exception("args is not an array");
		}
		if(!me()) array();
		
		$userid =  check_arg("userid",  "integer", $args, false);
		$minlat =  check_arg("minlat",  "float",   $args, false);
		$maxlat =  check_arg("maxlat",  "float",   $args, false);
		$minlong = check_arg("minlong", "float",   $args, false);
		$maxlong = check_arg("maxlong", "float",   $args, false);
		$limit =   check_arg("limit",   "limit",   $args, false);
		handle_errors();
		
		$sql = "SELECT loc.x as latitude, loc.y as longitude,
		               loc.timestamp, u.username, loc.userid
		        FROM maxxer_locations loc, users u 
				    WHERE u.userid = loc.userid
				    AND loc.mapversion = 'google'
	          AND u.account_status != 'locked'
	          AND u.timestamp > DATE_SUB( NOW(), INTERVAL 12 MONTH )";

		if($userid) {
			$sql .= " AND loc.userid = $userid";
		}
		if($minlat) {
			$sql .= " AND loc.x >= $minlat";
		}
		if($maxlat) {
			$sql .= " AND loc.x <= $maxlat";
		}
		if($minlong) {
			$sql .= " AND loc.y >= $minlong";
		}
		if($maxlong) {
			$sql .= " AND loc.y <= $maxlong";
		}
		
		$sql .= " ORDER BY timestamp DESC LIMIT $limit";
		
		$result = tmbo_query($sql);
		
		$rows = array();
		while($row = mysqli_fetch_assoc($result)) {
			if(!me()->squelched($row["userid"])) {
				$rows[] = $row;
			}
		}
		
		return $rows;
	}

?>

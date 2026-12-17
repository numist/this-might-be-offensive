<?php

class Upload {
	private static $gdata = array();
	private $data;

	public function __construct($info) {
		/*
		 * info must be an id or aggregate array.  for more information about aggregate arrays,
		 * see this file's header comment.  the Upload class supports the following nested
		 * aggregate arrays:
		 * 		* User data with keys prefixed by user_
		 */
		if(is_array($info)) {
			if(!array_key_exists("id", $info))
				throw new Exception("cannot prepopulate an Upload object without an id");

			// set up the object alias for this object's data in the global data structure
			if(!array_key_exists($info['id'], self::$gdata)) {
				// create if it doesn't already exist
				self::$gdata[$info['id']] = array('exists' => null);
			}
			$this->data =& self::$gdata[$info['id']];

			/*
			 * strip out keys that start with user_ into their own array,
			 * to be used to prepopulate a member User object in this Upload object
			 */
			$userarr = array();
			foreach($info as $key => $val) {
				if(strpos($key, "user_") === 0) {
					$userarr[substr($key, 5)] = $val;
				} else if($key != "exists") {
					$this->data[$key] = $val;
				}
			}

			/*
			 * grab the userid from the data as well, if available.  this will help
			 * rescue the failure case where user data not including the userid
			 * is included in the incoming data, which would cause it to be discarded
			 * and an error generated.
			 */
			if(array_key_exists("userid", $this->data))
				$userarr["userid"] = $this->data["userid"];

			// if we found any user data, create a User object from it.
			if(count($userarr) > 0) {
				$this->data["uploader"] = new User($userarr);
			}
		}
		/* it's a little silly that this conditional is the best way I can
		 * think of to test if a variable of any type is losslessly castable
		 * to an int (or already an int).  is_int() should be smarter.
		 */
		else if(is_intger($info)) {
			if(!array_key_exists($info, self::$gdata)) {
				self::$gdata[$info] = array('exists' => null);
			}
			$this->data =& self::$gdata[$info];
			$this->data['id'] = $info;
		} else {
			throw new Exception("type mismatch: constructor argument must be an integer or array");
		}
	}

	private function getUploadRow($element=false) {
		// if we haven't hit the db for this upload already, do it
		if(($element == false || !array_key_exists($element, $this->data)) &&
		   $this->data['exists'] === null) {
			// get information we need from the database.
			$sql = "SELECT * FROM offensive_uploads WHERE id = ".$this->data["id"];
			$result = tmbo_query($sql);
			
			// if the upload doesn't exist...  well what can we do?
			if(mysqli_num_rows($result) != 1) {
				$this->data['exists'] = false;
			} else {
				$row = mysqli_fetch_assoc($result);
				foreach($row as $key => $val) {
					$this->data[$key] = $val;
				}
				$this->data['exists'] = true;
			}
		}
		// fulfil the query
		if($element) {
			if(array_key_exists($element, $this->data))
				return $this->data[$element];
			// if not, register an error.
			throw new Exception("$element requested from offensive_uploads table, but was not available");
		}
		return $this->data['exists'];
	}
	
	public function exists() {
		return $this->getUploadRow() && $this->status() != "pending";
	}
	
	public function expired() {
		if(!$this->exists()) return true;
		if($this->file() == '') return true;
		return false;
	}
	
	/*
	 * functions that deal with data available in the database upload row
	 */
	
	public function id() {
		return $this->data["id"];
	}
	
	public function filename() {
		return $this->getUploadRow(__FUNCTION__);
	}
	
	public function timestamp() {
		return $this->getUploadRow(__FUNCTION__);
	}
	
	public function is_tmbo() {
		return ($this->getUploadRow("tmbo") == 1);
	}
	
	public function is_nsfw() {
		return ($this->getUploadRow("nsfw") == 1);
	}
	
	public function type() {
		return $this->getUploadRow(__FUNCTION__);
	}
	
	public function status() {
		return $this->getUploadRow(__FUNCTION__);
	}
	
	/*
	 * functions that deal with comment and vote information that are
	 * stored in the offensive_count_cache
	 */
	private function getCacheRow($element) {
		// try to close requests immediately if they are simple element queries
		if(!array_key_exists($element, $this->data)) {
			// get information we need from the database.
			$sql = "SELECT good AS goods, bad AS bads, tmbo AS tmbos, repost AS tiars, comments,
			        timestamp AS last_active, last_comment
			        FROM offensive_count_cache WHERE threadid = ".$this->data["id"];
			$result = tmbo_query($sql);
        	
			// if the upload doesn't exist...  well what can we do?
			if(mysqli_num_rows($result) != 1) return false;
        	
			$row = mysqli_fetch_assoc($result);
			foreach($row as $key => $val) {
				$this->data[$key] = $val;
			}
		}
      
		if(array_key_exists($element, $this->data))
			return $this->data[$element];
		// if not, register an error.
		throw new Exception("$element requested from offensive_count_cache table, but was not available");
	}
	
	private function cacheCount($type) {
		return is_intger($this->getCacheRow($type)) 
			? $this->getCacheRow($type)
			: 0;
	}
	
	public function goods() {
		return $this->cacheCount(__FUNCTION__);
	}
	
	public function bads() {
		return $this->cacheCount(__FUNCTION__);
	}
	
	public function tmbos() {
		return $this->cacheCount(__FUNCTION__);
	}
	
	public function tiars() {
		return $this->cacheCount(__FUNCTION__);
	}
	
	public function comments() {
		return $this->cacheCount(__FUNCTION__);
	}
	
	public function last_active() {
		$last_active = $this->getCacheRow("last_active");
		return ($last_active == null ? $this->timestamp() : $last_active);
	}
	
	/*
	 * when the newest comment with text was posted, or null if there is none.
	 */
	public function last_comment() {
		return $this->getCacheRow("last_comment");
	}

	/*
	 * username of the most recent commenter, or null if there are no comments.
	 * list queries (uploadsql()) prefetch this; otherwise it costs one query.
	 */
	public function last_commenter() {
		if(!array_key_exists("last_commenter", $this->data)) {
			$sql = "SELECT u.username FROM offensive_comments c, users u
			        WHERE c.fileid = ".(int)$this->data["id"]." AND u.userid = c.userid
			        ORDER BY c.id DESC LIMIT 1";
			$result = tmbo_query($sql);
			$row = mysqli_fetch_assoc($result);
			$this->data["last_commenter"] = $row ? $row["username"] : null;
		}
		return $this->data["last_commenter"];
	}

	/*
	 * id of the most recent comment, or null if there are no comments.
	 * list queries (uploadsql()) prefetch this; otherwise it costs one query.
	 */
	public function last_comment_id() {
		if(!array_key_exists("last_comment_id", $this->data)) {
			$sql = "SELECT MAX(id) AS id FROM offensive_comments
			        WHERE fileid = ".(int)$this->data["id"];
			$row = mysqli_fetch_assoc(tmbo_query($sql));
			$this->data["last_comment_id"] = $row ? $row["id"] : null;
		}
		return $this->data["last_comment_id"];
	}

	public function subscribed($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->subscribed($this);
	}

	public function subscribe($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->subscribe($this);
	}
	
	public function unsubscribe($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->unsubscribe($this);
	}
	
	public function clearSubscription($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->clearSubscription($this);
	}
	
	// how many users favorited this, where the query that found it counted
	// them (core_getuploads()'s favorites_desc), or null.
	public function favoriteCount() {
		return isset($this->data["favorites"]) ? (int)$this->data["favorites"] : null;
	}

	public function favorited($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->favorited($this);
	}

	public function updateSubscriptions($comment) {
		if(TMBO::readonly()) return;
		
		if(is_numeric($comment)) $comment = new Comment($comment);
		if(!$comment || !$comment->exists()) throw new Exception("invalid comment", 404);
		
		// Send realtime alert to all subscribed users
		$sql = "SELECT userid FROM offensive_subscriptions
            WHERE fileid = {$this->id()} AND commentid IS NULL";
		$result = tmbo_query($sql);
		$user_ids = array();
    while($row = mysqli_fetch_assoc($result)) {
			$user_ids[] = $row['userid'];
		}

		$user_ids_string = implode(',', $user_ids);
		// Do the DB stuff
		$sql = "UPDATE offensive_subscriptions SET commentid = {$comment->id()}
		        WHERE fileid = {$this->id()} AND userid IN ({$user_ids_string})";
		$result = tmbo_query($sql);
		
		foreach($user_ids as $user_id) {
			publishChange("subscription", array("/private/users/{$user_id}"), $comment->api_data());
		}
	}
	
	/*
	 * User slinging code
	 */
	
	public function uploader() {
		if(!array_key_exists("uploader", $this->data)) {
			if(array_key_exists("userid", $this->data)) {
				/*
				 * if we already have a userid, the User class can do the
				 * database work, it already knows how.
				 */
				$this->data["uploader"] = new User($this->getUploadRow("userid"));
			} else {
				/*
				 * if we have to go to the database anyway, we may as well
				 * grab the entire user row, to prevent a duplicate database call
				 * from the User class
				 */
				$sql = "SELECT u.* FROM users u
				        JOIN offensive_uploads up ON up.userid = u.userid
				        WHERE up.id = ".$this->id();
				
				$result = tmbo_query($sql);
				
				/* this error should be impossible.  if we ever hit it, we have a
				 * datastore inconsistency problem on our hands. */
				if(mysqli_num_rows($result) !== 1) {
					throw new Exception("user failure, user for this upload does not exist?");
				}
				
				$this->data["uploader"] = new User(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["uploader"];
	}
	
	/*
	 * comment slinging code
	 */
	public function getComments() {
		if(!$this->exists()) {
			require("offensive/404.php");
		}
		if(!array_key_exists("thecomments", $this->data)) {
			$this->data["thecomments"] = array();
			
			$sql = "SELECT com.*, ".Comment::editAgeColumns("com").",
			               u.userid AS user_userid,
			               u.username AS user_username,
			               u.created AS user_created,
			               u.account_status AS user_account_status,
			               u.timestamp AS user_timestamp
			        FROM offensive_comments com, users u
			        WHERE u.userid = com.userid AND fileid = ".$this->data["id"].
			       " ORDER BY timestamp ASC";
			$result = tmbo_query($sql);
			while($row = mysqli_fetch_assoc($result)) {
				$this->data["thecomments"][] = new Comment($row);
			}
		}
		
		return $this->data["thecomments"];
	}

	// the comments from the one with id $from on, oldest first. for showing
	// the end of a long thread without reading the rest of it.
	public function getCommentsFrom($from) {
		return $this->getCommentsBetween($from, PHP_INT_MAX);
	}

	// the comments with ids from $from to $to, oldest first.
	public function getCommentsBetween($from, $to) {
		$from = (int)$from;
		$to = (int)$to;
		$sql = "SELECT com.*, ".Comment::editAgeColumns("com").",
		               u.userid AS user_userid,
		               u.username AS user_username,
		               u.created AS user_created,
		               u.account_status AS user_account_status,
		               u.timestamp AS user_timestamp
		        FROM offensive_comments com, users u
		        WHERE u.userid = com.userid AND fileid = ".$this->id()." AND com.id BETWEEN $from AND $to
		        ORDER BY com.id ASC";
		$result = tmbo_query($sql);
		$comments = array();
		while($row = mysqli_fetch_assoc($result)) {
			$comments[] = new Comment($row);
		}
		return $comments;
	}

	// the id of the comment $skip comments before the one with id $id (0 is
	// the one right before it), or null if there aren't that many. a short
	// walk back along the fileid index, however long the thread is.
	public function commentIdBefore($id, $skip = 0) {
		$sql = "SELECT id FROM offensive_comments
		        WHERE fileid = ".$this->id()." AND id < ".(int)$id."
		        ORDER BY id DESC LIMIT 1 OFFSET ".(int)$skip;
		$row = mysqli_fetch_assoc(tmbo_query($sql));
		return $row ? (int)$row["id"] : null;
	}

	// the id of the comment $skip comments after the one with id $id (0 is
	// the one right after it), or null if there aren't that many.
	public function commentIdAfter($id, $skip = 0) {
		$sql = "SELECT id FROM offensive_comments
		        WHERE fileid = ".$this->id()." AND id > ".(int)$id."
		        ORDER BY id ASC LIMIT 1 OFFSET ".(int)$skip;
		$row = mysqli_fetch_assoc(tmbo_query($sql));
		return $row ? (int)$row["id"] : null;
	}

	// how many comments came before the one with id $id. counted from the
	// fileid index alone.
	public function commentCountBefore($id) {
		$sql = "SELECT COUNT(*) AS n FROM offensive_comments
		        WHERE fileid = ".$this->id()." AND id < ".(int)$id;
		$row = mysqli_fetch_assoc(tmbo_query($sql));
		return (int)$row["n"];
	}

	// how many comments came after the one with id $id.
	public function commentCountAfter($id) {
		$sql = "SELECT COUNT(*) AS n FROM offensive_comments
		        WHERE fileid = ".$this->id()." AND id > ".(int)$id;
		$row = mysqli_fetch_assoc(tmbo_query($sql));
		return (int)$row["n"];
	}

	// the good and bad votes cast before the comment with id $id, as
	// array(good, bad).
	public function votesBefore($id) {
		$sql = "SELECT SUM(vote = 'this is good') AS good, SUM(vote = 'this is bad') AS bad
		        FROM offensive_comments
		        WHERE fileid = ".$this->id()." AND id < ".(int)$id;
		$row = mysqli_fetch_assoc(tmbo_query($sql));
		return array((int)$row["good"], (int)$row["bad"]);
	}

	// whether the comment with id $id is in this thread.
	public function hasComment($id) {
		$sql = "SELECT 1 FROM offensive_comments WHERE id = ".(int)$id." AND fileid = ".$this->id();
		return mysqli_num_rows(tmbo_query($sql)) > 0;
	}

	/*
	 * upload slinging code
	 */
	public function next() {
		if(!array_key_exists("next", $this->data)) {
			$blocksql = "";
			if(me()) {
				$blocksql = "AND userid NOT IN (SELECT squelched FROM offensive_squelch WHERE userid = ".me()->id().")";
			}
			
			$sql = "SELECT * FROM offensive_uploads WHERE id > {$this->id()} AND type='{$this->type()}' AND status='normal'
			        $blocksql
              ORDER BY id ASC LIMIT 1";	
			$result = tmbo_query($sql);
			if(mysqli_num_rows($result) == 0) {
				$this->data["next"] = false;
			} else {
				$this->data["next"] = new Upload(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["next"];
	}
	
	public function next_filtered() {
		if(!me()) return $this->next();
		$me = me();
		
		if(!array_key_exists("next_filtered", $this->data)) {			
			$tmbo_sql = me()->getPref("hide_tmbo") ? " AND NOT tmbo " : "";
			$nsfw_sql = me()->getPref("hide_nsfw") ? " AND NOT nsfw " : "";

			$sql = "SELECT * FROM offensive_uploads WHERE id > {$this->id()} AND type='{$this->type()}' AND status='normal'
					$tmbo_sql
					$nsfw_sql
					AND userid NOT IN (SELECT squelched FROM offensive_squelch WHERE userid = {$me->id()})
					ORDER BY id ASC LIMIT 1";
			$result = tmbo_query($sql);
			if(mysqli_num_rows($result) == 0) {
				$this->data["next_filtered"] = false;
			} else {
				$this->data["next_filtered"] = new Upload(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["next_filtered"];
	}
	
	public function prev() {
		if(!array_key_exists("prev", $this->data)) {
			$blocksql = "";
			if(me()) {
				$blocksql = "AND userid NOT IN (SELECT squelched FROM offensive_squelch WHERE userid = ".me()->id().")";
			}
			$sql = "SELECT * FROM offensive_uploads WHERE id < {$this->id()} AND type='{$this->type()}' AND status='normal'
			       $blocksql
			       ORDER BY id DESC LIMIT 1";
			$result = tmbo_query($sql);
			if(mysqli_num_rows($result) == 0) {
				$this->data["prev"] = false;
			} else {
				$this->data["prev"] = new Upload(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["prev"];
	}

	public function prev_filtered() {
		if(!me()) return $this->prev();
		$me = me();

		if(!array_key_exists("prev_filtered", $this->data)) {
			$tmbo_sql = me()->getPref("hide_tmbo") ? " AND NOT tmbo " : "";
			$nsfw_sql = me()->getPref("hide_nsfw") ? " AND NOT nsfw " : "";
      
			$sql = "SELECT * FROM offensive_uploads WHERE id < {$this->id()} AND type='{$this->type()}' AND status='normal'
          			$tmbo_sql
          			$nsfw_sql
					AND userid NOT IN (SELECT squelched FROM offensive_squelch WHERE userid = {$me->id()} )
					ORDER BY id DESC LIMIT 1";
			$result = tmbo_query($sql);
			if(mysqli_num_rows($result) == 0) {
				$this->data["prev_filtered"] = false;
			} else {
				$this->data["prev_filtered"] = new Upload(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["prev_filtered"];
	}
	
	/*
	 * filtering code
	 */
	public function filtered() {
		return $this->squelched() ||
		       $this->filtered_nsfw() ||
		       $this->filtered_tmbo() ||
		       $this->filtered_bad();
	}
	
	public function blocked() {
		return (me() != false
			? me()->blocked($this->uploader())
			: false);
	}

	public function squelched() {
		return (me() != false
			? me()->squelched($this->uploader())
			: false);
	}
	
	public function filtered_nsfw() {
		return (me() != false
			? me()->getPref("hide_nsfw") == 1 && $this->is_nsfw() == 1
			: false);
	}
	
	public function filtered_tmbo() {
		return (me() != false
			? me()->getPref("hide_tmbo") == 1 && $this->is_tmbo() == 1
			: false);
	}
	
	public function filtered_bad() {
		return (me() != false
			? me()->getPref("hide_bad") == 1 && $this->is_bad()
			: false);
	}

	public function is_bad() {
		return ($this->bads() > 10 && $this->bads() / 9 > $this->goods());
	}
	
	/*
	 * string slinging code
	 */
	
	private function basePath($timestamp=null, $nopath=false) {
		if($timestamp == null) $timestamp = $this->timestamp();
		
		if(!is_intger($timestamp))
			$timestamp = strtotime($timestamp);
		
		$year = date( "Y", $timestamp );
		$month = date( "m", $timestamp );
		$day = date( "d", $timestamp );
		
		return ($nopath ? "" : get_include_path()."/")."offensive/uploads/$year/$month/$day/".$this->type()."/";
	}
		
	private function fileConform($path) {
		if($path == '' || !file_exists($path)) return false;
		
		$target = $this->basePath();
		ensureDirExists($target);
		$target .= $this->id()."_".$this->filename();
		
		// if timestamp is numeric, we want to move, not copy
		if(!rename($path, $target)) {
			trigger_error("rename($path, $target) failed", E_USER_WARNING);
			return false;
		}
		
		trigger_error("CONFORM: moved $path to $target", E_USER_NOTICE);
		return true;
	}
	
	public function file() {
		$id = $this->id();
		$filename = $this->filename();
				
		// uploads with files only
		if($this->type() == 'topic') {
			return '';
		}

		$retname = $this->basePath().$id."_".$filename;

		// if there are still files somewhere following the old naming scheme, this will flush them out.
		if(file_exists($this->basePath().$filename)) {
			rename($this->basePath().$filename, $retname);
		}

		if(file_exists($retname)) {
			return $retname;
		}
		
		/**********************************
		 * UH OH!  image not found!
		 * ignore the man behind the curtain
		 * maybe a backup restoration caused unicodes to break,
		 * or caused things to shift into yesterday.  or tomorrow.
		 * sigh.
		 */
		if(count(glob($this->basePath().$id."_*")) == 1) {
			list($ffilename) = glob($this->basePath().$id."_*");
			$filename = basename($ffilename);
			$filename = substr($ffilename, strpos($ffilename, "_") + 1);
			$sql = "UPDATE offensive_uploads SET timestamp=timestamp, filename = '".sqlEscape($filename)."' WHERE id = ".$this->id();
			tmbo_query($sql);
			return $ffilename;
		}
		
		$timestamp = strtotime($this->timestamp());
			
		$yesterday = $timestamp - 86400;
		$retname = $this->basePath($yesterday).$id."_".$filename;
		if($this->fileConform($retname)) return $retname;
			
		$tomorrow = $timestamp + 86400;
		$retname = $this->basePath($tomorrow).$id."_".$filename;
		if($this->fileConform($retname)) return $retname;

		return '';
	}
	
	public function URL() {
		// uploads with files only
		// if there's no file, why bother with a URL?
		if($this->type() == 'topic' || $this->file() == '') {
			return '';
		}

		return "/".$this->basePath($this->timestamp(), true)
		       .$this->id()."_".rawurlencode($this->filename());
	}
	
	private function thumbConform($path) {
		if($path == '' || !file_exists($path)) return false;
		
		$target = $this->basePath()."thumbs/";
		ensureDirExists($target);
		$target .= "th".$this->id().($this->type() == "audio" ? "" : getFileExtension($path));

		if(!rename($path, $target)) {
			trigger_error("rename($path, $target) failed", E_USER_WARNING);
		}

		trigger_error("CONFORM: moved $path to $target", E_USER_NOTICE);
		return true;
	}
	
	public function thumb() {
		$id = $this->id();
		$timestamp = $this->timestamp();
		$type = $this->type();
		$ext = getFileExtension($this->filename());
		$thumbpath = "thumbs/th$id".($type == "audio" ? "" : $ext);

		// files only
		if($type == 'topic') return '';

		$retname = $this->basePath().$thumbpath;

		if(file_exists($retname)) {
			return $retname;
		}
		
		/**********************************
		 * UH OH!  image not found!
		 * ignore the man behind the curtain
		 * what about yesterday?  or tomorrow?
		 */
		
		$timestamp = strtotime($timestamp);
			
		$yesterday = $timestamp - 86400;
		$retname = $this->basePath($yesterday).$thumbpath;
		if(Upload::thumbConform($retname)) return $retname;
			
		$tomorrow = $timestamp + 86400;
		$retname = $this->basePath($tomorrow).$thumbpath;
		if(Upload::thumbConform($retname)) return $retname;

		if($type == "audio") {
			return "";
		}
		
		// still no good :( … is there a big image we can create a thumb from?
		$bigfile = $this->file();
		if($bigfile == '') {
			return '';
		}
		
		$retname = $this->basePath().$thumbpath;
		$image = new Imagick($bigfile);
		// the file keeps its EXIF Orientation tag; the thumbnail won't
		$image->autoOrient();
		$image->setGravity(imagick::GRAVITY_CENTER);
		$image->flattenImages();
		if(!$image->cropThumbnailImage(133,100)) {
			trigger_error("ImageMagick/cropThumbnailImage failed", E_USER_WARNING);
			return "";
		}
		$image->setImagePage(0, 0, 0, 0);

		ensureDirExists(dirname($retname));
		if(!$image->writeImage($retname)) {
			trigger_error("ImageMagick/writeImage failed", E_USER_WARNING);
			return "";
		}
		$image->destroy();
		trigger_error("CONFORM: resized $bigfile to $retname", E_USER_NOTICE);
        
		return $retname;
	}
	
	/*
	 * yearbook photos get a square, avatar-sized copy for the profile page.
	 * Made at upload time; older yearbook photos get theirs the first time
	 * they're asked for.
	 */
	const PROFILE_PHOTO_SIZE = 300; // px square; shown at half that for 2x screens

	private function profilePhotoName() {
		return "thumbs/pp".$this->id().getFileExtension($this->filename());
	}

	public function profilePhoto() {
		if($this->type() != "avatar") return '';

		$retname = $this->basePath().$this->profilePhotoName();
		if(file_exists($retname)) {
			return $retname;
		}

		$bigfile = $this->file();
		if($bigfile == '') {
			return '';
		}

		try {
			$image = new Imagick($bigfile);
			// first frame only: an animated yearbook photo still animates on its own page
			$image->setFirstIterator();
			// the file keeps its EXIF Orientation tag; the copy won't
			$image->autoOrient();
			$image->setGravity(imagick::GRAVITY_CENTER);
			// never upscale a small photo
			$size = min(self::PROFILE_PHOTO_SIZE, $image->getImageWidth(), $image->getImageHeight());
			$image->cropThumbnailImage($size, $size);
			$image->setImagePage(0, 0, 0, 0);
			ensureDirExists(dirname($retname));
			$ok = $image->writeImage($retname);
			$image->destroy();
		} catch(ImagickException $e) {
			trigger_error("profile photo for ".$this->id()." failed: ".$e->getMessage(), E_USER_WARNING);
			return '';
		}

		if(!$ok) {
			trigger_error("ImageMagick/writeImage failed", E_USER_WARNING);
			return '';
		}

		return $retname;
	}

	public function profilePhotoURL() {
		if($this->profilePhoto() == '') {
			return '';
		}

		return "/".$this->basePath(null, true).$this->profilePhotoName();
	}

	public function thumbURL() {
		// images only
		// if the file or thumb don't exist, why bother?
		if($this->type() == 'topic' || $this->file() == '' || $this->thumb() == '') {
			return "/offensive/graphics/previewNotAvailable.gif";
		}
		
		return "/".$this->basePath(null, true)."thumbs/th".$this->id().
		       ($this->type() == "audio" ? "" : getFileExtension($this->filename()));
	}
	
	/*
	 * the images tab's and the yearbook's thumbnails: scaled to fit the grid's column (about
	 * 280px wide on desktop, the screen's width on a phone), so they're made
	 * big enough for sharp screens, as JPEG (some browsers still can't show
	 * WebP), in a file of their own so every other page that shows thumb()
	 * keeps the small one. made the first time they're asked for, but only a
	 * few per page view, because each one decodes the full-size upload;
	 * thumb() stands in for the rest until a later view, so old uploads get
	 * theirs only if someone looks, or from admin/largeThumbBackfill.php.
	 * a new upload gets its own as it's posted, when api_data() renders it
	 * for the realtime feed.
	 */
	const LARGE_THUMB_WIDTH = 600;
	const LARGE_THUMB_HEIGHT = 450;
	const LARGE_THUMB_QUALITY = 80;
	const LARGE_THUMBS_PER_REQUEST = 10;
	private static $largeThumbsMade = 0;

	private function largeThumbName() {
		return "thumbs/th".$this->id()."-".self::LARGE_THUMB_WIDTH.".jpg";
	}

	// whether the large thumbnail has been made
	public function hasLargeThumb() {
		return file_exists($this->basePath().$this->largeThumbName());
	}

	// $always makes it even past the per-request limit, for
	// admin/largeThumbBackfill.php
	public function largeThumb($always = false) {
		if($this->type() != "image" && $this->type() != "avatar") return '';

		$retname = $this->basePath().$this->largeThumbName();
		if(file_exists($retname)) {
			return $retname;
		}

		if(!$always && self::$largeThumbsMade >= self::LARGE_THUMBS_PER_REQUEST) {
			return '';
		}

		$bigfile = $this->file();
		if($bigfile == '') {
			return '';
		}
		// a failure counts too, so a page of broken uploads can't stall a view
		self::$largeThumbsMade++;

		// written beside the target and renamed into place, so a request
		// that finds the file never finds half of it
		$tmpname = $retname.".".getmypid().".tmp";
		try {
			$image = new Imagick($bigfile);
			// first frame only: an animated upload still animates on its own page
			$image->setFirstIterator();
			// the file keeps its EXIF Orientation tag; the thumbnail won't
			$image->autoOrient();
			if($this->type() == "avatar") {
				// a yearbook photo is mostly someone's head: cropping a
				// portrait to 4:3 would cut it off, so it's fitted instead
				$image->thumbnailImage(self::LARGE_THUMB_WIDTH, self::LARGE_THUMB_HEIGHT, true);
			} else {
				$image->setGravity(imagick::GRAVITY_CENTER);
				$image->cropThumbnailImage(self::LARGE_THUMB_WIDTH, self::LARGE_THUMB_HEIGHT);
			}
			$image->setImagePage(0, 0, 0, 0);
			$image->stripImage();
			// JPEG has no transparency: put a transparent PNG or GIF on white
			$image->setImageBackgroundColor("white");
			$image->setImageAlphaChannel(Imagick::ALPHACHANNEL_REMOVE);
			$image->setImageFormat("jpeg");
			$image->setImageCompressionQuality(self::LARGE_THUMB_QUALITY);
			ensureDirExists(dirname($retname));
			$ok = $image->writeImage("jpeg:".$tmpname) && rename($tmpname, $retname);
			$image->destroy();
		} catch(ImagickException $e) {
			trigger_error("large thumbnail for ".$this->id()." failed: ".$e->getMessage(), E_USER_WARNING);
			$ok = false;
		}

		if(!$ok) {
			if(file_exists($tmpname)) unlink($tmpname);
			trigger_error("large thumbnail for ".$this->id()." was not written", E_USER_WARNING);
			return '';
		}

		return $retname;
	}

	// the large thumbnail, or the small one while there isn't a large one yet
	public function largeThumbURL() {
		if($this->largeThumb() == '') {
			return $this->thumbURL();
		}

		return "/".$this->basePath(null, true).$this->largeThumbName();
	}

	/*
	 * Comment and vote counts as icons and numbers (see .comments and friends
	 * in styles/theme.css). The words are in .commentlabel, which is visually
	 * hidden, and the vote icons carry their own alt text, so screen readers
	 * still hear "27 comments good 14 bad 3". Realtime updates in main.inc,
	 * thumbs.inc, audio.inc and discussions.inc rewrite these spans by class.
	 */
	public function commentLabel($showvotes=true) {
		$comments = $this->comments();

		$retval = '<span class="comments">'.$comments.'</span>'
		         .'<span class="commentlabel">comment'.($comments == 1 ? "" : "s").'</span>';
		if(!$showvotes) return $retval;

		$retval .= '<span class="goods">'.$this->goods().'</span>'
		          .'<span class="bads">'.$this->bads().'</span>'
		          .($this->tmbos() > 0 ? '<span class="tmbos">'.$this->tmbos().'</span>' : "");
		return $retval;
	}

	public function htmlFilename($showtype=false) {
		$tags = array();

		if($showtype) {
			$tags[] = $this->type().":";
		}

		if($this->is_nsfw()) {
			$tags[] = "[nsfw]";
		}

		if($this->is_tmbo()) {
			$tags[] = "[tmbo]";
		}

		// TODO: consume tags from image name

		return (count( $tags ) > 0 ? "<span class=\"tags\">" . implode( "", $tags ) . "</span> " : "")
		       .htmlEscape($this->filename());
	}
	
	public function dimensions() {
		$file = $this->file();
		if(strlen($file) == 0) {
			trigger_error("tried to get dimensions for an upload without a file", E_USER_WARNING);
			return false;
		}
		
		if($this->type() == "audio") {
			trigger_error("no support yet for dimensions of audio files (or their album art)", E_USER_WARNING);
			return array("?", "?");
		}
		
		$arr = getimagesize($file);
		if($arr === false) {
			trigger_error($file." is not a valid image", E_USER_WARNING);
			return array("?", "?");
		}
		          // width  , height
		return array($arr[0], $arr[1]);
	}

	/*
	 * permissions code
	 */
	public function alreadyVoted($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->alreadyVoted($this);
	}
	
	public function canVote($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->canVote($this);
	}

	public function canComment($user=null) {
		if($user == null) $user = me();
		if(is_numeric($user)) $user = new User($user);
		if(!$user || !$user->exists()) throw new Exception("invalid user", 404);
		return $user->canComment($this);
	}

	public function channels() {
		return array(
			"/uploads/" . $this->id(),
			"/users/" . $this->uploader()->id()
		);
	}

	// API support
	public function api_data($include_html = false) {

		$ret = array(
				"id" => (int)$this->id(),
				"userid" => (int)$this->uploader()->id(),
				"filename" => $this->filename(),
				"timestamp" => $this->timestamp(),
				"nsfw" => $this->is_nsfw(),
				"tmbo" => $this->is_tmbo(),
				"type" => $this->type(),
				"username" => $this->uploader()->username(),
				"subscribed" => $this->subscribed(),
				"vote_good" => (int)$this->goods(),
				"vote_bad" => (int)$this->bads(),
				"vote_tmbo" => (int)$this->tmbos(),
				"vote_repost" => (int)$this->tiars(),
				"comments" => (int)$this->comments(),
				"filtered" => $this->filtered(),
				"last_active" => $this->last_active()
			);
		if($this->type() == "topic" && $include_html) {
			$upload = $this;
			ob_start();
			require("offensive/templates/listitem_topic.inc");
			$ret["html"] = ob_get_contents();
			ob_end_clean();
		}
		if($this->type() != "topic" && $this->file() != '') {
			$ret["link_file"] = $this->URL();
			if($include_html) {
				$upload = $this;
				ob_start();
				require("offensive/templates/listitem_file.inc");
				$ret["html"]["list"] = ob_get_contents();
				ob_end_clean();
			}
		}
		if(($this->type() == "image" || $this->type() == "avatar")
		   && $this->file() != "") {
			$arr = getimagesize($this->file());
			if($arr === false) { throw new Exception($this->file()." is not a valid image!?"); }
			
			$ret["width"] = $arr[0];
			$ret["height"] = $arr[1];
			
			$ret["link_thumb"] = $this->thumbURL();
			
			$arr = getimagesize($this->thumb());
			
			$ret["thumb_width"] = $arr[0];
			$ret["thumb_height"] = $arr[1];
			if($include_html) {
				ob_start();
				require("offensive/templates/thumbitem_file.inc");
				$ret["html"]["thumb"] = ob_get_contents();
				ob_end_clean();
			}
		}
		
		return $ret;
	}
}

?>

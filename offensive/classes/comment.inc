<?php

class Comment {
	private static $gdata = array();
	private $data = array();
	
	public function __construct($info) {
		$this->data = array();
		/*
		 * info must be an id or aggregate array.  for more information about aggregate arrays,
		 * see this file's header comment.  the Comment class supports the following nested
		 * aggregate arrays:
		 * 		* User data with keys prefixed by user_
		 *		* Uplaod data with keys prefixed by upload_
		 */
		if(is_array($info)) {
			if(!array_key_exists("id", $info))
				trigger_error("cannot prepopulate a Comment object without an id", E_USER_ERROR);

			/* prepopulate with everything.
			 * this trusts other portions of the code to DO THE RIGHT THING
			 * that might change if there are issues with location, yearbook, or posse
			 */
			if(!array_key_exists($info['id'], self::$gdata)) {
				self::$gdata[$info['id']] = array('exists' => null);
			}
			$this->data =& self::$gdata[$info['id']];

			/* strip out keys that start with user_ or upload_ into their own array,
			 * to be used to prepopulate a User or Upload object to go with this Comment object
			 */
			$userarr = array();
			$uplarr = array();
			foreach($info as $key => $val) {
				if(strpos($key, "user_") === 0) {
					$userarr[substr($key, 5)] = $val;
				} else if(strpos($key, "upload_") === 0) {
					$uplarr[substr($key, 7)] = $val;
				} else if($key != "exists"){
					$this->data[$key] = $val;
				}
			}

			/* rescue the userid from the data as well, this will help
			 * avoid the failure case where user data not including the userid
			 * is included in the incoming data.
			 */
			if(array_key_exists("userid", $this->data)) {
				$userarr["userid"] = $this->data["userid"];
			}
			if(count($userarr) > 0 && array_key_exists("userid", $userarr)) {
				$this->data["commenter"] = new User($userarr);
			}
			
			/* rescue the fileid as well, this will help avoid the failure case
			 * where file data not including the fileid
			 * is included in the incoming data
			 */
			if(array_key_exists("fileid", $this->data)) {
				$uplarr["id"] = $this->data["fileid"];
			}
			if(count($uplarr) > 0 && array_key_exists("id", $uplarr)) {
				$this->data["upload"] = new Upload($uplarr);
			}
			
		} else if(is_intger($info)) {
			// there's not a lot to do if the argument is just an int.
			if(!array_key_exists($info, self::$gdata)) {
				self::$gdata[$info] = array('exists' => null);
			}
			$this->data =& self::$gdata[$info];
			$this->data = array("id" => $info);
			
		} else {
			trigger_error("type mismatch: constructor argument must be an integer or array", E_USER_ERROR);
		}
	}
	
	private function getCommentRow($element=false) {
		// if we haven't hit the db for this upload already, do it
		if(($element == false || !array_key_exists($element, $this->data)) &&
		   (!array_key_exists('exists', $this->data) || $this->data['exists'] === null)) {
			// get information we need from the database.
			$sql = "SELECT *, ".self::editAgeColumns("offensive_comments")."
			        FROM offensive_comments WHERE id = ".$this->data["id"];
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
			trigger_error("$element requested from offensive_comments table, but was not available",
			              E_USER_ERROR);
		}
		return $this->data['exists'];
	}
	
	public function id() {
		return $this->data["id"];
	}

	/* the columns editSecondsLeft() needs, for any query that selects
	 * comments ($table is the comments table's name or alias there): how many
	 * seconds ago the comment was posted, and last saved. worked out by the
	 * database, whose clock wrote the timestamps. */
	public static function editAgeColumns($table) {
		return "UNIX_TIMESTAMP() - UNIX_TIMESTAMP($table.timestamp) AS edit_age,
		        UNIX_TIMESTAMP() - UNIX_TIMESTAMP(COALESCE($table.edited_at, $table.timestamp)) AS edit_since_saved";
	}

	/* drops what this request remembers about a comment, so the next Comment
	 * for it reads the database again. */
	public static function forget($id) {
		unset(self::$gdata[$id]);
	}

	/* when the comment was last edited, or null if it never was. */
	public function edited() {
		$edited = $this->getCommentRow("edited_at");
		return $edited ? $edited : null;
	}

	/* when the comment last changed: when it was last edited, or posted. */
	public function modified() {
		return $this->edited() ? $this->edited() : $this->timestamp();
	}

	/* how many times the comment has been edited. */
	public function revision() {
		return (int)$this->getCommentRow("revision");
	}

	/* seconds left for its author to start editing it, 0 if they can't.
	 * the same for every viewer: whether the viewer is the author is up to
	 * the caller. */
	public function editSecondsLeft() {
		// a comment with no text can only have its vote changed
		if(commentEditWindow() == 0 ||
		   ($this->getCommentRow("comment") === "" && !$this->getCommentRow("vote"))) return 0;
		return commentEditSecondsLeft($this->getCommentRow("edit_age"),
		                              $this->getCommentRow("edit_since_saved"));
	}

	/* the comment's text over time, oldest first, as arrays of revision,
	 * comment (raw text), vote (null for none) and timestamp (when that
	 * version was written). the last is the current one. squelching is up to
	 * the caller. */
	public function history() {
		$id = (int)$this->id();
		$current = $this->revision();
		$ret = array();
		if($current > 0) {
			// a row at or past the current revision is a save that didn't land
			$result = tmbo_query("SELECT revision, comment, vote, created FROM offensive_comment_revisions
			                      WHERE commentid = $id AND revision < $current ORDER BY revision");
			while($row = mysqli_fetch_assoc($result)) {
				$ret[] = array("revision" => (int)$row["revision"],
				               "comment" => $row["comment"],
				               "vote" => $row["vote"],
				               "timestamp" => $row["created"]);
			}
		}
		$ret[] = array("revision" => $current,
		               "comment" => $this->getCommentRow("comment"),
		               "vote" => $this->vote(),
		               "timestamp" => $this->modified());
		// "none" is no vote. no vote recorded (a row from before votes could
		// change) is the same vote as the next version.
		for($i = count($ret) - 2; $i >= 0; $i--) {
			if($ret[$i]["vote"] === null) {
				$ret[$i]["vote"] = $ret[$i + 1]["vote"];
			} else if($ret[$i]["vote"] === "none") {
				$ret[$i]["vote"] = null;
			}
		}
		return $ret;
	}

	/* a vote ("this is good", "this is bad" or null) the way a comment shows
	 * it beside its author (commentVotes() in templates/comment_parts.inc),
	 * or "" for none. */
	public static function voteHTML($vote) {
		if($vote !== "this is good" && $vote !== "this is bad") return "";
		$class = $vote == "this is good" ? "good" : "bad";
		return "<span class=\"comment_votes\"><span class=\"vote $class\"><span>[ $vote ]</span></span></span>";
	}
	
	public function exists() {
		return $this->getCommentRow();
	}
	
	public function vote() {
		return $this->getCommentRow(__FUNCTION__);
	}
	
	public function tmbo() {
		/* the database requires sanitization and type enforcement:
		 *
		 * mysql> select distinct offensive from offensive_comments;
		 * +-----------+
		 * | offensive |
		 * +-----------+
		 * |         0 | 
		 * |         1 | 
		 * |      NULL | 
		 * +-----------+
		 * 3 rows in set (12.21 sec)
		 *
		 * thus this code is more clever than it really should need to be.
		 */
		
		return (1 == $this->getCommentRow("offensive") ? true : false);
	}
	
	public function tiar() {
		/* the database requires sanitization and type enforcement:
		 *
		 * 	mysql> select distinct repost from offensive_comments;
		 *  +--------+
		 *  | repost |
		 *  +--------+
		 *  |   NULL | 
		 *  |      1 | 
		 *  |      0 | 
		 *  +--------+
		 *  3 rows in set (14.39 sec)
		 *
		 * thus this code is more clever than it really should need to be.
		 */
		
		return (1 == $this->getCommentRow("repost") ? true : false);
	}
	
	public function timestamp() {
		return $this->getCommentRow(__FUNCTION__);
	}
	
	public function text() {
		$comment = $this->getCommentRow("comment");
		if($this->squelched() && strlen($comment) > 0) {
			$comment = "yes, there's a comment. no, you can't see it.";
		}
		return $comment;
	}
	
	/* $previews adds previews to links that have one (see LinkPreview),
	 * for pages that load the css for them. */
	public function HTMLcomment($previews = false) {
		$comment = $this->text();
		if($comment == "") return "";

		if($this->squelched()) {
			return "<div class='squelched'>[ squelched ]</div>";
		}

		$comment = self::formatHTML($comment, $this->id(), $previews);

		if($this->blocked()) {
			return "<span class='blocked'>$comment</span>";
		}

		return $comment;
	}

	// how many steps one diff may take before it gives up and shows the whole
	// text replaced. a few small edits to a long comment take a few thousand.
	const DIFF_BUDGET = 200000;

	/* what an edit changed, from raw text $old to raw text $new, as HTML:
	 * word by word, with <del> for what it took out and <ins> for what it
	 * put in. the words are escaped but not formatted (no links, quotes or
	 * mentions), since a change can start or end inside any of those. */
	public static function diffHTML($old, $new) {
		// words, runs of spaces, and each punctuation mark on its own, so a
		// comma that became a period doesn't mark the whole word changed.
		// bytes past ascii count as word characters, so a utf-8 character
		// is never cut in two
		$split = '/(\s+|[^\w\s\x80-\xff])/';
		$a = preg_split($split, $old, -1, PREG_SPLIT_DELIM_CAPTURE | PREG_SPLIT_NO_EMPTY);
		$b = preg_split($split, $new, -1, PREG_SPLIT_DELIM_CAPTURE | PREG_SPLIT_NO_EMPTY);

		$ops = self::diffOps($a, $b);
		if($ops === null) {
			// too different to line up within the budget: all of it changed
			$ops = array();
			foreach($a as $t) $ops[] = array("-", $t);
			foreach($b as $t) $ops[] = array("+", $t);
		}

		// blocks of unchanged text and of changes, as array(kind, removed,
		// added); an unchanged block has its text in both.
		$blocks = array();
		foreach($ops as $op) {
			$kind = $op[0] === "=" ? "=" : "change";
			if(count($blocks) == 0 || end($blocks)[0] !== $kind) {
				$blocks[] = array($kind, "", "");
			}
			$last = count($blocks) - 1;
			if($op[0] !== "+") $blocks[$last][1] .= $op[1];
			if($op[0] !== "-") $blocks[$last][2] .= $op[1];
		}

		// a short stretch left alone between two changes is usually a
		// coincidence ("the", "and", a space) rather than something the edit
		// kept, and splitting the change there makes a rewrite unreadable.
		// it joins the changes when it's shorter than half of each of them.
		do {
			$joined = false;
			for($i = 1; $i < count($blocks) - 1; $i++) {
				if($blocks[$i][0] !== "=") continue;
				$kept = strlen(trim($blocks[$i][1]));
				$before = max(strlen($blocks[$i - 1][1]), strlen($blocks[$i - 1][2]));
				$after = max(strlen($blocks[$i + 1][1]), strlen($blocks[$i + 1][2]));
				if($kept * 2 < $before && $kept * 2 < $after || $kept == 0) {
					array_splice($blocks, $i - 1, 3, array(array("change",
						$blocks[$i - 1][1].$blocks[$i][1].$blocks[$i + 1][1],
						$blocks[$i - 1][2].$blocks[$i][2].$blocks[$i + 1][2])));
					$joined = true;
					break;
				}
			}
		} while($joined);

		// in a change, what it took out, then what it put in
		$html = "";
		foreach($blocks as $block) {
			if($block[0] === "=") {
				$html .= nl2br(htmlEscape($block[1]));
				continue;
			}
			if($block[1] !== "") $html .= "<del>".nl2br(htmlEscape($block[1]))."</del>";
			if($block[2] !== "") $html .= "<ins>".nl2br(htmlEscape($block[2]))."</ins>";
		}
		return $html;
	}

	/* the shortest edit from token list $a to $b (myers' O(ND) diff), as
	 * array("=" | "-" | "+", token) in order, removals before additions.
	 * null when that takes more than DIFF_BUDGET steps. */
	private static function diffOps($a, $b) {
		$n = count($a);
		$m = count($b);

		// the same tokens at either end need no search
		$head = 0;
		while($head < $n && $head < $m && $a[$head] === $b[$head]) $head++;
		$tail = 0;
		while($tail < $n - $head && $tail < $m - $head && $a[$n - 1 - $tail] === $b[$m - 1 - $tail]) $tail++;
		$ma = array_slice($a, $head, $n - $head - $tail);
		$mb = array_slice($b, $head, $m - $head - $tail);
		$n = count($ma);
		$m = count($mb);

		// v[k] is how far along $ma the furthest path on diagonal k reaches;
		// trace keeps each round's v to walk back along
		$v = array(1 => 0);
		$trace = array();
		$steps = 0;
		$found = $n == 0 && $m == 0;
		for($d = 0; !$found; $d++) {
			$trace[] = $v;
			for($k = -$d; $k <= $d; $k += 2) {
				if($k == -$d || ($k != $d && $v[$k - 1] < $v[$k + 1])) {
					$x = $v[$k + 1];
				} else {
					$x = $v[$k - 1] + 1;
				}
				$y = $x - $k;
				while($x < $n && $y < $m && $ma[$x] === $mb[$y]) {
					$x++;
					$y++;
				}
				$v[$k] = $x;
				$steps += $d + 1;
				if($x >= $n && $y >= $m) {
					$found = true;
					break;
				}
			}
			if($steps > self::DIFF_BUDGET) return null;
		}

		// walk back from the end
		$middle = array();
		$x = $n;
		$y = $m;
		for($d = count($trace) - 1; $d > 0; $d--) {
			$v = $trace[$d];
			$k = $x - $y;
			$prev = ($k == -$d || ($k != $d && $v[$k - 1] < $v[$k + 1])) ? $k + 1 : $k - 1;
			$px = $v[$prev];
			$py = $px - $prev;
			while($x > $px && $y > $py) {
				$middle[] = array("=", $ma[--$x]);
				$y--;
			}
			if($prev == $k + 1) {
				$middle[] = array("+", $mb[--$y]);
			} else {
				$middle[] = array("-", $ma[--$x]);
			}
		}
		while($x > 0 && $y > 0) {
			$middle[] = array("=", $ma[--$x]);
			$y--;
		}
		$middle = array_reverse($middle);

		// removals before additions within each run of changes
		$ops = array();
		foreach(array_slice($a, 0, $head) as $t) $ops[] = array("=", $t);
		$removed = array();
		$added = array();
		foreach($middle as $op) {
			if($op[0] === "-") $removed[] = $op;
			else if($op[0] === "+") $added[] = $op;
			else {
				array_push($ops, ...$removed, ...$added);
				$removed = array();
				$added = array();
				$ops[] = $op;
			}
		}
		array_push($ops, ...$removed, ...$added);
		foreach(array_slice($a, count($a) - $tail) as $t) $ops[] = array("=", $t);
		return $ops;
	}

	/* comment text as HTML: escaped, with quotes, mentions, emphasis and
	 * links. $id names the link previews. squelching and blocking are up to
	 * the caller. a comment's earlier revisions go through here too. */
	public static function formatHTML($comment, $id, $previews = false) {
		$comment = self::blockquotes(htmlEscape($comment));

		// URLS from tmbo domains should all point to the one the user is currently using
		$p = array("/http[s]?:\\/\\/([a-zA-z0-9]*\\.)*themaxx\\.com/i",
		           "/http[s]?:\\/\\/([a-zA-z0-9]*\\.)*tmbo\\.org/i",
		           "/http[s]?:\\/\\/([a-zA-z0-9]*\\.)*thismight\\.be/i",
		          );
		$r = "https://".$_SERVER['HTTP_HOST'];
		$comment = preg_replace( $p, $r, $comment );

		// mentions become placeholders until the end, so emphasis can't
		// break up a name like @gravy_boat_ and linkify leaves them alone
		$mentions = array();
		foreach(array_reverse(self::mentions($comment)) as $m) {
			$mentions[] = '<a href="'.htmlEscape(Link::user($m['user'])).'">'
			            .substr($comment, $m['offset'], $m['length']).'</a>';
			$comment = substr_replace($comment, "\x02".(count($mentions) - 1)."\x02",
			                          $m['offset'], $m['length']);
		}

		$comment = self::emphasis($comment);

		// linkify all bare URLs
		$comment = " ".$comment." ";
		$p = '/(http[s]?:\\/\\/[^\s<>]+)/i';
		$n = 0;
		$comment = preg_replace_callback( $p, function($m) use ($previews, $id, &$n) {
			$link = '<a href="'.Link::withCommentParam($m[1]).'" rel="nofollow">'.$m[1].'</a>';
			if(!$previews) return $link;
			return LinkPreview::html(html_entity_decode($m[1], ENT_QUOTES), "lp".$id."-".$n++, $link);
		}, $comment );
		$comment = trim($comment);

		$comment = preg_replace_callback('/\x02(\d+)\x02/', function($m) use ($mentions) {
			return $mentions[$m[1]];
		}, $comment);

		return nl2br($comment);
	}
	
	/* @username mentions of existing users in raw or htmlEscape()d text, as
	 * array('offset', 'length', 'user') in order, offset and length in bytes
	 * and covering the @. an @ right after a letter, digit, ., -, / or @
	 * doesn't start one, so me@example.com isn't a mention, and nothing
	 * inside a url is, so x.com/@someone isn't either. names may end in .,
	 * - or _, so @ray. at the end of a sentence is "ray." if that user exists
	 * and "ray" otherwise. */
	public static function mentions($text) {
		// same length, so offsets in $masked are offsets in $text
		$masked = preg_replace_callback('/http[s]?:\/\/[^\s<>]+/i', function($m) {
			return str_repeat("\x01", strlen($m[0]));
		}, $text);
		if(!preg_match_all('/(?<![a-z0-9.@\/-])@([a-z0-9_.-]+)/i', $masked, $found,
		                   PREG_SET_ORDER | PREG_OFFSET_CAPTURE)) {
			return array();
		}
		// a pathological comment shouldn't turn into a huge query
		$found = array_slice($found, 0, 50);

		// every name each match could be, longest first
		$names = array();
		foreach($found as $i => $m) {
			$names[$i] = array();
			for($name = $m[1][0]; $name !== ""; $name = substr($name, 0, -1)) {
				$names[$i][] = $name;
				if(!preg_match('/[._-]$/', $name)) break;
			}
		}
		self::lookUpUsernames(array_merge(...$names));

		$ret = array();
		foreach($found as $i => $m) {
			foreach($names[$i] as $name) {
				$user = self::$usernames[strtolower($name)];
				if(!$user) continue;
				$ret[] = array('offset' => $m[0][1], 'length' => strlen($name) + 1, 'user' => $user);
				break;
			}
		}
		return $ret;
	}

	/* adds this comment's mentions to the unread lists of the users it
	 * mentions. a mention inside a quote is someone else's, so it doesn't
	 * count, nor do mentions of the commenter or of anyone who has squelched
	 * them, and only the first few users count, so one comment can't fill
	 * everyone's unread list. */
	public function recordMentions() {
		$this->addMentions($this->mentionedUsers($this->getCommentRow("comment")));
	}

	/* after an edit from $old: mentions the edit added are recorded as for a
	 * new comment, and ones it took out are withdrawn from the unread lists
	 * of those who haven't seen them yet. people mentioned both before and
	 * after aren't told again. */
	public function updateMentions($old) {
		$before = $this->mentionedUsers($old);
		$after = $this->mentionedUsers($this->getCommentRow("comment"));

		$removed = array_map("intval", array_keys(array_diff_key($before, $after)));
		if(count($removed) > 0) {
			tmbo_query("DELETE FROM offensive_mentions WHERE commentid = ".(int)$this->id()."
			            AND userid IN (".implode(",", $removed).")");
		}
		$this->addMentions(array_diff_key($after, $before));
	}

	/* the users $text mentions who count for recordMentions(), by userid. */
	private function mentionedUsers($text) {
		if(strpos($text, "@") === false) return array();

		// blockquotes() nests them, so this takes each outermost one whole
		$text = preg_replace('/<blockquote>(?:[^<]|<(?!\/?blockquote>)|(?R))*<\/blockquote>/', "\n",
		                     self::blockquotes(htmlEscape($text)));

		$commenter = $this->commenter();
		$users = array();
		foreach(self::mentions($text) as $m) {
			$user = $m['user'];
			if($user->id() == $commenter->id() || $user->squelched($commenter)) continue;
			$users[$user->id()] = $user;
		}
		return array_slice($users, 0, 10, true);
	}

	private function addMentions($users) {
		if(count($users) == 0) return;

		$fileid = $this->upload()->id();
		$rows = array();
		foreach($users as $id => $user) {
			$rows[] = "($id, $fileid, {$this->id()})";
		}
		tmbo_query("INSERT IGNORE INTO offensive_mentions (userid, fileid, commentid)
		            VALUES ".implode(",", $rows));

		foreach($users as $id => $user) {
			publishChange("subscription", array("/private/users/$id"), $this->api_data());
		}
	}

	// is this one of the viewer's unread mentions? only for comments from
	// core_unreadcomments(), which sets unread_mention.
	public function unreadMention() {
		return !empty($this->data["unread_mention"]);
	}

	// lowercase username => User, or false for no such user. memoized per
	// request so a page of comments looks each name up once.
	private static $usernames = array();

	private static function lookUpUsernames($names) {
		$missing = array();
		foreach($names as $name) {
			$key = strtolower($name);
			if(array_key_exists($key, self::$usernames)) continue;
			self::$usernames[$key] = false;
			$missing[] = "'".sqlEscape($name)."'";
		}
		if(count($missing) == 0) return;

		$result = tmbo_query("SELECT userid, username FROM users
		                      WHERE username IN (".implode(",", $missing).")");
		while($row = mysqli_fetch_assoc($result)) {
			self::$usernames[strtolower($row['username'])] = new User($row);
		}
	}

	/* lines starting with > (as in email and markdown) become a blockquote,
	 * >> a quote within it. $comment is already escaped, so > is &gt;. a
	 * line that starts with an emoticon such as >_< or >.< isn't a quote.
	 *
	 * each blockquote comes out on one line with <br />s inside, and the
	 * blank lines around it go, since its margin sets it apart: nl2br would
	 * otherwise add a line after it, and b/ truncates a comment by lines.
	 */
	private static function blockquotes($comment) {
		if(strpos($comment, "&gt;") === false) return $comment;

		// a quote line: its depth, and its text without the >s
		$quote = function($line) {
			if(!preg_match('/^[ \t]*((?:&gt;[ \t]*)+)(.*)$/', $line, $m)) return false;
			if(!preg_match('/\s$/', $m[1]) &&
			   preg_match('/^(?:[_.,:;^=()|*~-]|&lt;|&#39;)/', $m[2])) return false;
			return array(substr_count($m[1], "&gt;"), rtrim($m[2]));
		};

		$lines = preg_split('/\r\n|\r|\n/', $comment);
		$out = array();
		for($i = 0; $i < count($lines); $i++) {
			$run = array();
			for($j = $i; $j < count($lines) && ($q = $quote($lines[$j])) !== false; $j++) {
				$run[] = $q;
			}
			// a > on its own is a blank line inside a quote, not a quote
			while(count($run) && $run[0][1] === "") array_shift($run);
			if(count($run) == 0) {
				$out[] = $lines[$i];
				continue;
			}
			while($run[count($run) - 1][1] === "") array_pop($run);

			$html = "";
			$depth = 0;
			$text = false;
			foreach($run as $q) {
				// a blank line stays at the depth it's in
				if($q[1] === "") $q[0] = $depth;
				if($depth == $q[0] && $text) $html .= "<br />";
				for(; $depth < $q[0]; $depth++) $html .= "<blockquote>";
				for(; $depth > $q[0]; $depth--) $html .= "</blockquote>";
				$html .= $q[1];
				$text = true;
			}
			$html .= str_repeat("</blockquote>", $depth);

			while(count($out) && trim($out[count($out) - 1]) === "") array_pop($out);
			if(count($out)) $html = array_pop($out).$html;
			for(; $j < count($lines) && trim($lines[$j]) === ""; $j++);
			if($j < count($lines) && $quote($lines[$j]) === false) {
				$html .= $lines[$j++];
			}
			$out[] = $html;
			$i = $j - 1;
		}
		return implode("\n", $out);
	}

	public function upload() {
		if(!array_key_exists("upload", $this->data)) {
			if(array_key_exists("fileid", $this->data)) {
				/*
				 * if we already have a userid, the User class can do the
				 * database work, it already knows how.
				 */
				$this->data["upload"] = new Upload($this->getCommentRow("fileid"));
			} else {
				/*
				 * if we have to go to the database anyway, we may as well
				 * grab the entire user row, to prevent a duplicate database call
				 * from the User class
				 */
				$sql = "SELECT up.* FROM offensive_uploads up
				        JOIN offensive_comments com ON up.id = com.fileid
				        WHERE com.id = ".$this->id();
				
				$result = tmbo_query($sql);
				
				/* this error should be impossible.  if we ever hit it, we have a
				 * datastore inconsistency problem on our hands. */
				if(mysqli_num_rows($result) !== 1) {
					trigger_error("upload failure, upload for this comment does not exist?", E_USER_ERROR);
				}
				
				$this->data["upload"] = new Upload(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["upload"];
	}

	/*
	 * User slinging code
	 */
	public function commenter() {
		if(!array_key_exists("commenter", $this->data)) {
			if(array_key_exists("userid", $this->data)) {
				/*
				 * if we already have a userid, the User class can do the
				 * database work, it already knows how.
				 */
				$this->data["commenter"] = new User($this->data["userid"]);
			} else {
				/*
				 * if we have to go to the database anyway, we may as well
				 * grab the entire user row, to prevent a duplicate database call
				 * from the User class
				 */
				$sql = "SELECT u.* FROM users u, offensive_comments com 
				        WHERE u.userid = com.userid AND com.id = ".$this->data["id"];
				
				$result = tmbo_query($sql);
				if(mysqli_num_rows($result) !== 1)
					trigger_error("user failure, user for this comment does not exist?", E_USER_ERROR);
				$this->data["commenter"] = new User(mysqli_fetch_assoc($result));
			}
		}
		
		return $this->data["commenter"];
	}
	
	public function blocked() {
		return me()->blocked($this->commenter());
	}
	
	public function squelched() {
		return me()->squelched($this->commenter());
	}

	public function channels() {
		return array(
			"/uploads/" . $this->upload()->id(),
			"/users/" . $this->commenter()->id()
		);
	}

	public function api_data($include_html = false) {
		$ret = array(
			"fileid" => $this->upload()->id(),
			"filename" => $this->upload()->filename(),
			"id" => $this->id(),
			"timestamp" => $this->timestamp(),
			"userid" => $this->commenter()->id(),
			"username" => $this->commenter()->username()
		);

		if($this->vote()) {
			$ret["vote"] = $this->vote();
		}
		if($this->tmbo()) {
			$ret["tmbo"] = $this->tmbo();
		}
		if($this->tiar()) {
			$ret["tiar"] = $this->tiar();
		}
		
		if($this->unreadMention()) {
			$ret["mention"] = true;
		}

		if($this->revision() > 0) {
			$ret["edited"] = $this->edited();
			$ret["revision"] = $this->revision();
		}

		$text = $this->text();
		if($text) {
			// This dance is to fix old encoding issues (issue #89)
			if( json_encode($text) === false ) {
				$ret["comment"] = utf8_encode($text);
			} else {
				$ret["comment"] = $text;
			}
		}

		if($include_html) {
			ob_start();
			$comment = $this;
			require('offensive/templates/comment.inc');
			$ret["html"] = ob_get_contents();
			ob_end_clean();
		}

		return $ret;
	}

	/* markdown-style **bold**, __bold__, *italic* and _italic_ in
	 * htmlEscape()d comment text. stricter than markdown so that snake_case,
	 * 2*3*4, f*ck, ^_^, ¯\_(ツ)_/¯ and "* item" lists stay as typed: a marker
	 * only opens after the start of a line, whitespace, an opening bracket or
	 * quote, or a tag, and only closes before the end of a line, whitespace,
	 * punctuation, or a tag. emphasis never spans a line or a tag other than
	 * its own, and never touches a url. */
	private static function emphasis($text) {
		$urls = array();
		$text = preg_replace_callback('/http[s]?:\/\/[^\s<>]+/i', function($m) use (&$urls) {
			$urls[] = $m[0];
			return "\x01".(count($urls) - 1)."\x01";
		}, $text);

		$open = '(?<=^|[\s(\[{>*_]|&quot;|&#39;)';
		$close = '(?=$|[\s.,!?:;)\]}<*_\/-]|&)';
		foreach(array('\*', '_') as $c) {
			// bold first, so ***both*** nests as <strong><em>
			$text = preg_replace('/'.$open.'(?<!'.$c.')'.$c.$c.'(?!\s|'.$c.$c.')([^\n<]*?)(?<!\s)'.$c.$c.'(?!'.$c.')'.$close.'/m',
			                     '<strong>$1</strong>', $text);
		}
		foreach(array('\*', '_') as $c) {
			// a nested span inside italic must be whole, or the tags would cross
			$inner = '(?:[^\n<]|<(strong|em)>[^\n<]*<\/\2>)';
			$text = preg_replace('/'.$open.'(?<!'.$c.')'.$c.'(?!\s|'.$c.')('.$inner.'*?)(?<!\s)'.$c.'(?!'.$c.')'.$close.'/m',
			                     '<em>$1</em>', $text);
		}

		return preg_replace_callback('/\x01(\d+)\x01/', function($m) use ($urls) {
			return $urls[$m[1]];
		}, $text);
	}
}

?>

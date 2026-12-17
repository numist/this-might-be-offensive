<?php

require_once("offensive/assets/core.inc");
require_once("offensive/assets/contributions.inc");
require_once("offensive/assets/hof.inc");
require_once("offensive/assets/favorites.inc");

// a pic page opened from a list other than the main feed (a user's
// contributions, the yearbook, the hall of fame, images by latest
// comment, a user's favorites) steps through that list instead: newer/older, the arrow
// keys and swiping all follow its links. the list is named in the URL
// (&ctx=...), so a link can be shared and back works, and nothing is kept
// in the session. browsing a list doesn't move the pickup link, which
// marks how far through the main feed the viewer has read, unless the
// list is the one the pickup link belongs to.
abstract class PicContext {

	// the list the request names, or null for the main feed. a list that
	// doesn't hold $upload is ignored.
	static function fromRequest($upload) {
		$ctx = isset($_REQUEST['ctx']) && is_string($_REQUEST['ctx']) ? $_REQUEST['ctx'] : "";
		if($ctx === "contributions") {
			return ContributionsContext::fromRequest($upload);
		}
		if($ctx === "yearbook") {
			return YearbookContext::fromRequest($upload);
		}
		if($ctx === "hof") {
			return HofContext::fromRequest($upload);
		}
		if($ctx === "commented") {
			return CommentedContext::fromRequest($upload);
		}
		if($ctx === "favorited") {
			return FavoritedContext::fromRequest($upload);
		}
		if($ctx === "favorites") {
			return FavoritesContext::fromRequest($upload);
		}
		return null;
	}

	protected $upload;

	function __construct($upload) {
		$this->upload = $upload;
	}

	// what to append to a pic page link to keep browsing this list.
	abstract function query();

	// the list itself, for the index link.
	abstract function listLink();

	// "bob's contributions, by votes", as HTML.
	abstract function describe();

	// the neighbor shown above (before) or below (after) $upload in the
	// list, or false at either end.
	abstract protected function neighbor($before);

	// the link from the header back to the main feed.
	function backLabel() {
		return "back to the main feed";
	}

	// whether viewing an upload in this list moves the pickup link.
	function movesPickup() {
		return false;
	}

	// labels for the links to the item before and after. a list in date
	// order keeps the main feed's.
	function labels() {
		return array("newer", "older");
	}

	function before() {
		return $this->cached(true);
	}

	function after() {
		return $this->cached(false);
	}

	function link($upload) {
		return Link::upload($upload).$this->query();
	}

	// the upload's comments, still browsing this list, so the links
	// back to the pic page keep it.
	function threadLink($upload) {
		return Link::thread($upload).$this->query();
	}

	// query() as hidden form fields, for a form that redirects back.
	function hiddenFields() {
		parse_str(ltrim($this->query(), "&"), $params);
		$html = "";
		foreach($params as $name => $value) {
			$html .= '<input type="hidden" name="'.htmlEscape($name).'" value="'.htmlEscape($value).'"/>';
		}
		return $html;
	}

	private $neighbors = array();

	private function cached($before) {
		if(!array_key_exists((int)$before, $this->neighbors)) {
			$this->neighbors[(int)$before] = $this->neighbor($before);
		}
		return $this->neighbors[(int)$before];
	}

	// the main feed's filters (Upload::next_filtered()): squelched users
	// and, if the viewer hides them, nsfw and tmbo uploads.
	protected function filterSql() {
		$sql = me()->getPref("hide_tmbo") ? " AND NOT up.tmbo" : "";
		$sql .= me()->getPref("hide_nsfw") ? " AND NOT up.nsfw" : "";
		$squelched = array_map("intval", me()->squelched_list());
		if(count($squelched)) {
			$sql .= " AND up.userid NOT IN (".implode(",", $squelched).")";
		}
		return $sql;
	}

	// the uploads the list is drawn from, as uploadsql() gives them.
	protected function baseSql() {
		return uploadsql();
	}

	// the first upload past $upload in the list's order, as keyset
	// pagination: $cols are the list's sort columns, all descending (or
	// all ascending, with $ascending), and $values $upload's values for
	// them. before means toward the top. $hints are index hints, as
	// table => hint, like core_getuploads() gives its lists.
	protected function keyset($where, $cols, $values, $before, $hints = array(), $ascending = false) {
		$up = $before != $ascending;
		$cmp = $up ? ">" : "<";
		$dir = $up ? "ASC" : "DESC";
		$order = array();
		foreach($cols as $col) {
			$order[] = "$col $dir";
		}
		// spelled out rather than as a row comparison, (a, b) < (x, y),
		// which MariaDB can't walk an index for: on the hall of fame
		// that's 1ms against 160ms for 400,000 uploads.
		$past = array();
		for($i = 0; $i < count($cols); $i++) {
			$terms = array();
			for($j = 0; $j < $i; $j++) {
				$terms[] = "{$cols[$j]} = {$values[$j]}";
			}
			$terms[] = "{$cols[$i]} $cmp {$values[$i]}";
			$past[] = "(".implode(" AND ", $terms).")";
		}
		$sql = $this->baseSql()." $where".$this->filterSql()."
		       AND (".implode(" OR ", $past).")
		       ORDER BY ".implode(", ", $order)."
		       LIMIT 1";
		foreach($hints as $table => $hint) {
			$sql = str_replace($table, "$table $hint", $sql);
		}
		$result = tmbo_query($sql);
		$row = mysqli_fetch_assoc($result);
		return $row ? new Upload($row) : false;
	}
}

// ?c=contributions&userid=<id>&sort=<sort>, in the same order. its
// discussions are skipped, since they have no pic page.
class ContributionsContext extends PicContext {
	private $user;
	private $sort;
	private $thumbs;

	static function fromRequest($upload) {
		if(!isset($_REQUEST['userid']) || !is_intger($_REQUEST['userid'])) {
			return null;
		}
		$user = $upload->uploader();
		if($user->id() != $_REQUEST['userid'] || me()->squelched($user)) {
			return null;
		}
		return new ContributionsContext($upload, $user, contributionsSort(), contributionsThumbs());
	}

	// $thumbs only takes the index link back to the thumbnail view: the
	// thumbnails leave out discussions, which this skips anyway.
	function __construct($upload, $user, $sort, $thumbs) {
		parent::__construct($upload);
		$this->user = $user;
		$this->sort = $sort;
		$this->thumbs = $thumbs;
	}

	function query() {
		return contributionsContextQuery($this->user->id(), $this->sort, $this->thumbs);
	}

	function listLink() {
		return contributionsLink($this->user->id(), $this->sort, $this->thumbs);
	}

	function describe() {
		$name = $this->user->username();
		$orders = array("" => "newest first", "votes" => "by votes", "years" => "by votes within each year");
		return '<a href="'.$this->listLink().'">'.htmlEscape($name)."'".(substr($name, -1) == "s" ? "" : "s")
		       ." contributions</a>, ".$orders[$this->sort];
	}

	function labels() {
		return $this->sort === "" ? parent::labels() : array("prev", "next");
	}

	// contributionsQuery()'s orders. like it, this reads all of the user's
	// uploads from the userid index, which is cheap even for a prolific one.
	protected function neighbor($before) {
		$u = $this->upload;
		$id = (int)$u->id();
		$good = (int)$u->goods();
		// contributionsQuery() breaks ties in votes by the count cache's id
		$caid = "(SELECT id FROM offensive_count_cache WHERE threadid = $id)";
		if($this->sort == "votes") {
			$cols = array("ca.good", "ca.id");
			$values = array($good, $caid);
		} else if($this->sort == "years") {
			$cols = array("YEAR(up.timestamp)", "ca.good", "ca.id");
			$values = array((int)substr($u->timestamp(), 0, 4), $good, $caid);
		} else {
			$cols = array("up.timestamp", "up.id");
			$values = array("'".sqlEscape($u->timestamp())."'", $id);
		}
		$where = "AND up.userid = ".(int)$this->user->id()." AND up.type <> 'topic'";
		return $this->keyset($where, $cols, $values, $before, array("offensive_uploads up" => "USE KEY (userid)"));
	}
}

// ?c=yearbook&sort=<sort>: the newest yearbook photo of each user seen in
// the last year or in memoriam, as core_getyearbook() lists them, a few hundred at most.
class YearbookContext extends PicContext {
	private $sort;
	private $list;

	// sort => array(column, ascending, description)
	private static function sorts() {
		return array(
			"uname_asc" => array("u.username", true, "by username"),
			"uname_desc" => array("u.username", false, "by username, z to a"),
			"date_desc" => array("up.id", false, "newest first"),
			"date_asc" => array("up.id", true, "oldest first"),
		);
	}

	static function fromRequest($upload) {
		if(!self::holds($upload)) {
			return null;
		}
		$sort = isset($_REQUEST['sort']) && is_string($_REQUEST['sort']) ? $_REQUEST['sort'] : "";
		if(!array_key_exists($sort, self::sorts())) {
			return null;
		}
		$list = isset($_REQUEST['view']) && $_REQUEST['view'] === "list";
		return new YearbookContext($upload, $sort, $list);
	}

	// whether $upload is in the yearbook: its uploader's newest photo, from
	// the last year, of an account that isn't locked. a profile links its
	// photo into the yearbook whether or not it's still there.
	private static function holds($upload) {
		if($upload->type() != "avatar") {
			return false;
		}
		$user = $upload->uploader();
		$newest = $user->yearbook();
		return $newest && $newest->id() == $upload->id()
		       && $user->status() != "locked"
		       && strtotime($upload->timestamp()) > strtotime("-12 months");
	}

	// the viewer's yearbook sort, as ?c=yearbook remembers it.
	static function viewerSort() {
		$sort = me()->getPref("sortorder_yearbook");
		if($sort == "date") {
			$sort = "date_desc";
		}
		return array_key_exists($sort, self::sorts()) ? $sort : "uname_asc";
	}

	function __construct($upload, $sort, $list) {
		parent::__construct($upload);
		$this->sort = $sort;
		$this->list = $list;
	}

	function query() {
		return yearbookContextQuery($this->sort, $this->list);
	}

	function listLink() {
		return yearbookLink($this->sort, $this->list);
	}

	function describe() {
		$sorts = self::sorts();
		return '<a href="'.$this->listLink().'">the yearbook</a>, '.$sorts[$this->sort][2];
	}

	// the yearbook's pickup link is the one for yearbook photos.
	function movesPickup() {
		return true;
	}

	function labels() {
		if($this->sort == "date_desc") return array("newer", "older");
		if($this->sort == "date_asc") return array("older", "newer");
		return array("prev", "next");
	}

	protected function neighbor($before) {
		$sorts = self::sorts();
		list($col, $ascending) = $sorts[$this->sort];
		$value = $col == "up.id"
		         ? (int)$this->upload->id()
		         : "'".sqlEscape($this->upload->uploader()->username())."'";
		$where = "AND up.type = 'avatar'
		          AND up.id = (SELECT MAX(newest.id) FROM offensive_uploads newest
		                       WHERE newest.type = 'avatar' AND newest.userid = up.userid)
		          AND u.account_status != 'locked'
		          AND (u.timestamp > DATE_SUB(NOW(), INTERVAL 12 MONTH) OR u.account_status = 'memoriam')";
		return $this->keyset($where, array($col), array($value), $before, array(), $ascending);
	}
}

// what a pic page link carries to browse the yearbook in $sort. $list
// only takes the index link back to the list view.
function yearbookContextQuery($sort, $list = false) {
	return "&ctx=yearbook&sort=".rawurlencode($sort).($list ? "&view=list" : "");
}

// the yearbook in $sort, as thumbnails or with $list as a list.
function yearbookLink($sort, $list = false) {
	return Link::content("yearbook")."&sort=".rawurlencode($sort).($list ? "&view=list" : "");
}

// the hall of fame's views: all time, the top 10 of each year, or one
// year (?c=hof, &t=years, &y=<year>), in the same order. an old link to the
// past 24 hours (&t=today) browses all time. like the lists, it leaves out cellophane's images.
class HofContext extends PicContext {
	private $view;
	private $year;
	private $thumbs;

	static function fromRequest($upload) {
		if($upload->type() != "image" || $upload->uploader()->id() == 1138) {
			return null;
		}
		$t = isset($_REQUEST['t']) && is_string($_REQUEST['t']) ? $_REQUEST['t'] : "";
		$year = false;
		if(isset($_REQUEST['y']) && is_intger($_REQUEST['y'])) {
			$year = (int)$_REQUEST['y'];
			$view = "year";
			if($year != (int)substr($upload->timestamp(), 0, 4)) {
				return null;
			}
		} else if($t === "years") {
			$view = "years";
			if(self::yearRank($upload->id()) === false) {
				return null;
			}
		} else {
			$view = "hof";
		}
		return new HofContext($upload, $view, $year, isset($_REQUEST['view']) && $_REQUEST['view'] === "thumbs");
	}

	// where an upload is in the by year view's list, or false.
	private static function yearRank($id) {
		foreach(hofYearRanks(10) as $i => $rank) {
			if($rank[0] == $id) {
				return $i;
			}
		}
		return false;
	}

	function __construct($upload, $view, $year, $thumbs) {
		parent::__construct($upload);
		$this->view = $view;
		$this->year = $year;
		$this->thumbs = $thumbs;
	}

	function query() {
		return hofContextQuery($this->view, $this->year, $this->thumbs);
	}

	function listLink() {
		return Link::content("hof").substr($this->query(), strlen("&ctx=hof"));
	}

	function describe() {
		$what = array("hof" => "all time", "years" => "by year", "year" => (string)$this->year);
		return '<a href="'.$this->listLink().'">the hall of fame</a>, '.$what[$this->view];
	}

	function labels() {
		return array("prev", "next");
	}

	protected function neighbor($before) {
		$id = (int)$this->upload->id();
		$where = "AND up.type = 'image' AND up.userid <> 1138";

		if($this->view == "years") {
			// the next of the cached ranks that the viewer's filters let
			// through, in one query
			$ranks = hofYearRanks(10);
			$at = self::yearRank($id);
			$ids = array();
			foreach($before ? array_reverse(array_slice($ranks, 0, $at)) : array_slice($ranks, $at + 1) as $rank) {
				$ids[] = (int)$rank[0];
			}
			if(count($ids) == 0) {
				return false;
			}
			$list = implode(",", $ids);
			$result = tmbo_query(uploadsql()." $where".$this->filterSql()."
			                     AND up.id IN ($list) ORDER BY FIELD(up.id, $list) LIMIT 1");
			$row = mysqli_fetch_assoc($result);
			return $row ? new Upload($row) : false;
		}

		// core_getuploads()'s votes_desc, and its index hints
		$cols = array("ca.good", "ca.id");
		$values = array((int)$this->upload->goods(), "(SELECT id FROM offensive_count_cache WHERE threadid = $id)");
		if($this->view == "hof") {
			$hints = array("offensive_uploads up" => "USE KEY (status_type_id)",
			               "offensive_count_cache ca" => "USE KEY (good)");
		} else {
			// a year: sorting its images is cheaper than walking every
			// image by votes to find the next one in it
			$hints = array("offensive_uploads up" => "USE KEY (t_t_id)");
			$where .= " AND up.timestamp > '".($this->year - 1)."-12-31 23:59:59'
			            AND up.timestamp < '".($this->year + 1)."-01-01 00:00:00'";
		}
		$hints["users u"] = "USE KEY (PRIMARY)";
		return $this->keyset($where, $cols, $values, $before, $hints);
	}
}

// what a pic page link carries to browse a hall of fame view: "hof" (all
// time), "years", or a year with $year.
// $thumbs only takes the index link back to the thumbnail view.
function hofContextQuery($view, $year, $thumbs = false) {
	$thumbs = $thumbs ? "&view=thumbs" : "";
	if($year) return "&ctx=hof&y=".(int)$year.$thumbs;
	if($view == "years") return "&ctx=hof&t=years".$thumbs;
	return "&ctx=hof".$thumbs;
}

// ?c=main (or ?c=thumbs) with &sort=commented_desc: images by their
// newest comment with text (a vote alone doesn't count), as
// core_getuploads() lists them. images without one aren't in it.
//
// a comment moves its image to the top of this list, so a link carries
// where the image was when the link was made (&at=, its newest comment
// then): commenting on it and coming back keeps prev/next where they were
// rather than jumping to the top.
class CommentedContext extends PicContext {
	private $at;

	static function fromRequest($upload) {
		if($upload->type() != "image") {
			return null;
		}
		$at = isset($_REQUEST['at']) && is_string($_REQUEST['at'])
		      && preg_match('/^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d$/', $_REQUEST['at'])
		      ? $_REQUEST['at'] : $upload->last_comment();
		if(!$at) {
			return null;
		}
		return new CommentedContext($upload, $at);
	}

	function __construct($upload, $at) {
		parent::__construct($upload);
		$this->at = $at;
	}

	function query() {
		return commentedContextQuery($this->at);
	}

	// each upload in the list at its own place.
	function link($upload) {
		return Link::upload($upload).commentedContextQuery($upload->last_comment());
	}

	// the list in the view the viewer last used, like the main feed's index.
	function listLink() {
		return Link::content(me()->getPref("index") == "thumbs" ? "thumbs" : "main")."&sort=commented_desc";
	}

	function describe() {
		return '<a href="'.$this->listLink().'">images</a>, by latest comment';
	}

	function labels() {
		return array("prev", "next");
	}

	// the main feed is these same images, in date order.
	function backLabel() {
		return "back to chronological";
	}

	// core_getuploads()'s commented_desc and its index. this upload is left
	// out, since it may have moved up past $at since.
	protected function neighbor($before) {
		$id = (int)$this->upload->id();
		$cols = array("ca.last_comment", "ca.id");
		$values = array("'".sqlEscape($this->at)."'", "(SELECT id FROM offensive_count_cache WHERE threadid = $id)");
		$hints = array("offensive_count_cache ca" => "USE KEY (ca_last_comment)",
		               "users u" => "USE KEY (PRIMARY)");
		return $this->keyset("AND up.type = 'image' AND up.id <> $id", $cols, $values, $before, $hints);
	}
}

// what a pic page link carries to browse images by latest comment, from
// an upload whose newest comment was posted at $at.
function commentedContextQuery($at) {
	return "&ctx=commented&at=".rawurlencode($at);
}

// ?c=favorites&userid=<id>&sort=<sort>, in the same order, if its owner
// lets the viewer see it. discussions are skipped, since they have no pic
// page. the uploads come from the owner's favorites, so even a long list
// is cheap to walk.
class FavoritesContext extends PicContext {
	private $user;
	private $sort;
	private $thumbs;

	static function fromRequest($upload) {
		if(!isset($_REQUEST['userid']) || !is_intger($_REQUEST['userid']) || $upload->type() == "topic") {
			return null;
		}
		$user = new User($_REQUEST['userid']);
		if(!$user->exists() || !$user->favoritesVisibleTo(me()) || !$user->favorited($upload)) {
			return null;
		}
		return new FavoritesContext($upload, $user, favoritesSort(), favoritesThumbs());
	}

	// $thumbs only takes the index link back to the thumbnail view.
	function __construct($upload, $user, $sort, $thumbs) {
		parent::__construct($upload);
		$this->user = $user;
		$this->sort = $sort;
		$this->thumbs = $thumbs;
	}

	function query() {
		return favoritesContextQuery($this->user->id(), $this->sort, $this->thumbs);
	}

	function listLink() {
		return favoritesLink($this->user, $this->sort, $this->thumbs);
	}

	function describe() {
		$name = $this->user->username();
		$whose = $this->user->id() == me()->id() ? "your" : htmlEscape($name)."'".(substr($name, -1) == "s" ? "" : "s");
		$orders = array("" => "recently favorited first", "commented" => "by latest comment",
		                "newest" => "newest first", "votes" => "by votes");
		return '<a href="'.$this->listLink().'">'.$whose.' favorites</a>, '.$orders[$this->sort];
	}

	function labels() {
		return $this->sort === "newest" ? parent::labels() : array("prev", "next");
	}

	protected function baseSql() {
		return favoritesSql($this->user->id());
	}

	// favoritesQuery()'s orders. uploads without a text comment sort
	// last by latest comment, as a date older than any comment.
	protected function neighbor($before) {
		$u = $this->upload;
		$id = (int)$u->id();
		if($this->sort == "commented") {
			$cols = array("COALESCE(ca.last_comment, '1000-01-01')", "up.id");
			$values = array("(SELECT COALESCE(last_comment, '1000-01-01') FROM offensive_count_cache WHERE threadid = $id)", $id);
		} else if($this->sort == "newest") {
			$cols = array("up.timestamp", "up.id");
			$values = array("'".sqlEscape($u->timestamp())."'", $id);
		} else if($this->sort == "votes") {
			$cols = array("ca.good", "up.id");
			$values = array((int)$u->goods(), $id);
		} else {
			$cols = array("f.created", "f.fileid");
			$values = array("(SELECT created FROM offensive_favorites WHERE userid = ".(int)$this->user->id()." AND fileid = $id)", $id);
		}
		return $this->keyset("AND up.type <> 'topic'", $cols, $values, $before);
	}
}

// ?c=main (or ?c=thumbs) with &sort=favorites_desc: images by how many
// users favorited them, as core_getuploads() lists them. images no one
// favorited aren't in it. the counts are read when the page is, so a
// favorite since the list was shown can move an image a place.
class FavoritedContext extends PicContext {

	static function fromRequest($upload) {
		if($upload->type() != "image" || self::count($upload) == 0) {
			return null;
		}
		return new FavoritedContext($upload);
	}

	private static function count($upload) {
		$result = tmbo_query("SELECT COUNT(*) AS n FROM offensive_favorites WHERE fileid = ".(int)$upload->id());
		$row = mysqli_fetch_assoc($result);
		return (int)$row["n"];
	}

	function query() {
		return favoritedContextQuery();
	}

	// the list in the view the viewer last used, like the main feed's index.
	function listLink() {
		return Link::content(me()->getPref("index") == "thumbs" ? "thumbs" : "main")."&sort=favorites_desc";
	}

	function describe() {
		return '<a href="'.$this->listLink().'">images</a>, most favorited';
	}

	function labels() {
		return array("prev", "next");
	}

	// the main feed is these same images, in date order.
	function backLabel() {
		return "back to chronological";
	}

	// core_getuploads()'s favorites_desc: the counts, from the fileid key.
	protected function baseSql() {
		return str_replace("FROM offensive_uploads up,",
		                   "FROM (SELECT fileid, COUNT(*) AS favorites FROM offensive_favorites GROUP BY fileid) fc
		                    JOIN offensive_uploads up ON up.id = fc.fileid,", uploadsql());
	}

	protected function neighbor($before) {
		$id = (int)$this->upload->id();
		return $this->keyset("AND up.type = 'image'", array("fc.favorites", "up.id"),
		                     array(self::count($this->upload), $id), $before);
	}
}

// what a pic page link carries to browse images by most favorited.
function favoritedContextQuery() {
	return "&ctx=favorited";
}

?>
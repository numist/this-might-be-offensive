<?php

require_once("offensive/assets/core.inc");

// a user's favorites (the toggles on the pic and comments pages), listed
// on ?c=favorites and browsed from the pic page (FavoritesContext in
// picContext.inc).

// the sorts, as ?sort= value => label. latest comment counts text
// comments only, like the images list's, and favorites without any go
// last. votes puts discussions, which can't be voted on, after the
// uploads, newest first.
function favoritesSorts() {
	return array("" => "recently favorited", "commented" => "latest comment", "newest" => "newest", "votes" => "votes");
}

function favoritesSort() {
	return isset($_REQUEST['sort']) && is_string($_REQUEST['sort'])
	       && array_key_exists($_REQUEST['sort'], favoritesSorts()) ? $_REQUEST['sort'] : "";
}

function favoritesLink($them, $sort, $thumbs = false) {
	return Link::content("favorites").($them->id() == me()->id() ? "" : "&userid=".$them->id())
	       .($sort === "" ? "" : "&sort=$sort").($thumbs ? "&view=thumbs" : "");
}

// a page of $usrid's favorites in the given sort. a user's favorites
// come from the userid_created key, and even a long list is few enough
// to sort.
function favoritesQuery($usrid, $sort, $limit, $offset) {
	$usrid = (int)$usrid;
	$limit = (int)$limit;
	$offset = (int)$offset;
	if($sort == "commented") {
		$order = "ca.last_comment IS NULL, ca.last_comment DESC, up.id DESC";
	} else if($sort == "newest") {
		$order = "up.timestamp DESC, up.id DESC";
	} else if($sort == "votes") {
		$order = "up.type = 'topic', ca.good DESC, up.id DESC";
	} else {
		$order = "f.created DESC, f.fileid DESC";
	}
	$sql = favoritesSql($usrid)."
	       ORDER BY $order
	       LIMIT $limit OFFSET $offset";
	$result = tmbo_query($sql);
	$uploads = array();
	while($row = mysqli_fetch_assoc($result)) {
		$uploads[] = new Upload($row);
	}
	return $uploads;
}

// uploadsql() for $usrid's favorites, as f.
function favoritesSql($usrid) {
	return str_replace("FROM offensive_uploads up,",
	                   "FROM offensive_favorites f JOIN offensive_uploads up ON up.id = f.fileid,",
	                   uploadsql())
	       ." AND f.userid = ".(int)$usrid;
}

// whether a link asked for the thumbnail view. the page itself follows
// listViewThumbs(); this tells the pic page which view to link back to.
function favoritesThumbs() {
	return isset($_REQUEST['view']) && $_REQUEST['view'] === "thumbs";
}

// what a pic page link carries to browse $usrid's favorites in $sort.
function favoritesContextQuery($usrid, $sort, $thumbs = false) {
	return "&ctx=favorites&userid=".(int)$usrid.($sort === "" ? "" : "&sort=$sort").($thumbs ? "&view=thumbs" : "");
}

?>
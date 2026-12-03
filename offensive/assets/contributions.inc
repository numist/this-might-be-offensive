<?php

// a user's uploads, as listed on their profile (the newest few) and on
// ?c=contributions (all of them, a page at a time): newest first with a
// heading per year, by votes, or by votes within each year, as a list or,
// on ?c=contributions, as thumbnails when the viewer picked those for the
// images tab (listViewThumbs()).

// the sorts, as ?sort= value => label.
function contributionsSorts() {
	return array("" => "newest", "votes" => "votes, all time", "years" => "votes, by year");
}

// the sort asked for, or "" for newest first.
function contributionsSort() {
	return isset($_REQUEST['sort']) && is_string($_REQUEST['sort'])
	       && array_key_exists($_REQUEST['sort'], contributionsSorts()) ? $_REQUEST['sort'] : "";
}

// whether a link asked for the thumbnail view. the page itself follows
// listViewThumbs(); this tells the pic page which view to link back to.
function contributionsThumbs() {
	return isset($_REQUEST['view']) && $_REQUEST['view'] === "thumbs";
}

function contributionsLink($usrid, $sort, $thumbs = false) {
	return Link::content("contributions")."&userid=".(int)$usrid.($sort === "" ? "" : "&sort=$sort").($thumbs ? "&view=thumbs" : "");
}

// what a pic page link carries to browse this list (see picContext.inc).
function contributionsContextQuery($usrid, $sort, $thumbs = false) {
	return "&ctx=contributions&userid=".(int)$usrid.($sort === "" ? "" : "&sort=$sort").($thumbs ? "&view=thumbs" : "");
}

// the "view" and "sort by" controls, laid out like the image list's.
function contributionsSortLinks($usrid, $sort, $thumbs) {
?>
	<div id="commands">
		<div><?= viewLinks(contributionsLink($usrid, $sort)."&view=list", contributionsLink($usrid, $sort, true), $thumbs ? thumbnailSize() : "list") ?></div>
		<div>sort by:
<?php
	$first = true;
	foreach(contributionsSorts() as $key => $label) {
		echo $first ? "" : " · ";
		$first = false;
		if($key === $sort) {
			?><strong><?= $label ?></strong><?php
		} else {
			?><a href="<?= contributionsLink($usrid, $key, $thumbs) ?>"><?= $label ?></a><?php
		}
	}
?>
		</div>
	</div>
<?php
}

// a page of a user's uploads in the given sort. the votes sorts leave out
// discussions, which can't be voted on, and so do thumbnails, since
// discussions have none.
// a user's uploads come from the userid index, and even a prolific user
// has few enough that sorting them all is cheap. without the hint MariaDB
// intersects userid with the status index, which takes twice as long for
// a user with 20,000 uploads, and core_getuploads' newest first hint
// (t_t_id) needs a type, so without one it reads the whole table.
function contributionsQuery($usrid, $sort, $limit, $offset, $thumbs = false) {
	$usrid = (int)$usrid;
	$limit = (int)$limit;
	$offset = (int)$offset;
	$where = $sort != "" || $thumbs ? "AND up.type <> 'topic'" : "";
	if($sort == "votes") {
		$order = "ca.good DESC, ca.id DESC";
	} else if($sort == "years") {
		$order = "YEAR(up.timestamp) DESC, ca.good DESC, ca.id DESC";
	} else {
		$order = "up.timestamp DESC, up.id DESC";
	}
	$sql = uploadsql()." AND up.userid = $usrid $where
	       ORDER BY $order
	       LIMIT $limit OFFSET $offset";
	$sql = str_replace("offensive_uploads up", "offensive_uploads up USE KEY (userid)", $sql);
	$result = tmbo_query($sql);
	$uploads = array();
	while($row = mysqli_fetch_assoc($result)) {
		$uploads[] = new Upload($row);
	}
	return $uploads;
}

// a list of uploads. with $byYear, the uploads come newest year first and
// each year gets a heading and a list of its own, like the hall of fame's
// by year view. $ctxQuery goes on each pic page link, so the pic page
// steps through this list. with $thumbs, the lists are of thumbnails like
// the thumbnail view of the image list (?c=thumbs), and the page puts them
// in a .grid_thumbs box.
function contributionsList($uploads, $byYear, $ctxQuery = "", $thumbs = false) {
	$year = null;
	foreach($uploads as $upload) {
		$thisYear = substr($upload->timestamp(), 0, 4);
		if($year === null || ($byYear && $thisYear !== $year)) {
			if($year !== null) {
				?></ul>
<?php
			}
			if($byYear) {
				?><h3><?= $thisYear ?></h3>
<?php
			}
			?>
	<ul<?= $thumbs ? "" : ' class="imagelist"' ?>>
<?php
			$year = $thisYear;
		}
		if($thumbs) {
			require("offensive/templates/thumbitem_file.inc");
			continue;
		}
		?>
		<li>
<?php
		// a discussion has no votes, so its bubble goes before the title
		// like the discussions list, and the counts column is left empty.
		// where the bubble sits tells a discussion from an image, so only
		// other types (audio) keep a type prefix.
		if($upload->type() == 'topic') {
?>
			<div><a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel(false) ?></a> <a href="<?= Link::upload($upload) ?>"><?= $upload->htmlFilename() ?></a></div>
<?php
		} else {
?>
			<div><a href="<?= Link::upload($upload).$ctxQuery ?>"><?= $upload->htmlFilename($upload->type() != 'image') ?></a></div>
			<div><a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel() ?></a></div>
<?php
		}
?>
		</li>
		<?php
	}
	if($year !== null) {
		?></ul>
<?php
	}
}

?>
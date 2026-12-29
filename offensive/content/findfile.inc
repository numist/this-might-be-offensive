<?php
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once( 'offensive/assets/functions.inc' );
	require_once('offensive/assets/classes.inc');
	require_once('offensive/assets/tabs.inc');
	require_once('offensive/assets/searchForms.inc');
	require_once('offensive/assets/imageSearch.inc');

	function start() {
		mustLogIn();
		
		if(!isset($_REQUEST['findfile']))
			header("Location: ./");
	}

	function head() {
		JS::add("/offensive/js/finduser.js");
		if(imageSearchEnabled()) {
			JS::add("/offensive/js/imagesearch.js");
		}
	}

	function body() {
// XXX: _REQUEST['since'] gives a lower timestamp bound -- I forget why I wanted this...

		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ?
			    $_REQUEST['p'] : 0;
		$start = $page * $numPerPage;
		$find = $_REQUEST['findfile'];
		$thumbs = listViewThumbs();
		$trimmed = trim($find);
		// with image search on, sub-tabs switch between the name matches
		// (the default) and the pictures that look like what was typed
		// (images=1). only the shown tab's search runs, except that a search
		// with no name matches goes on to the pictures. images=0 asks for the
		// name matches even when there are none, which is where the "title
		// matches" tab goes.
		$tabs = imageSearchEnabled() && $trimmed !== "";
		$images = $tabs && imageSearchWanted();
		$titlesAsked = isset($_REQUEST["images"]) && $_REQUEST["images"] === "0";

		$result = null;
		$noTitles = false;
		if(!$images) {
			$sql = "SELECT offensive_uploads.*,
						users.username AS user_username,
						offensive_count_cache.good AS goods, offensive_count_cache.bad AS bads,
						offensive_count_cache.tmbo AS tmbos, offensive_count_cache.comments
						FROM offensive_uploads, users, offensive_count_cache
						WHERE offensive_uploads.filename LIKE '%".sqlEscape($find)."%'
						AND offensive_uploads.userid = users.userid
						AND offensive_count_cache.threadid = offensive_uploads.id
						AND offensive_uploads.status != 'pending'
						ORDER BY offensive_uploads.timestamp DESC
						LIMIT $start, $numPerPage;
					";
			$result = tmbo_query($sql, 5);

			if($tabs && !$titlesAsked && $page == 0 && mysqli_num_rows($result) == 0) {
				$images = true;
				$noTitles = true;
			}
		}

		// the title tab shows how many names match, up to 100 ("100+"). a
		// name search can't use an index, so an exact count would read every
		// upload; capped, it stops at the 101st match. page 1 of the title
		// tab already holds the answer.
		$titleCount = null;
		if($tabs) {
			if($result !== null && $page == 0) {
				$titleCount = mysqli_num_rows($result);
			} else {
				$countSql = "SELECT COUNT(*) FROM (SELECT 1
						FROM offensive_uploads, users, offensive_count_cache
						WHERE offensive_uploads.filename LIKE '%".sqlEscape($find)."%'
						AND offensive_uploads.userid = users.userid
						AND offensive_count_cache.threadid = offensive_uploads.id
						AND offensive_uploads.status != 'pending'
						LIMIT ".($numPerPage + 1).") AS matches";
				$titleCount = (int)mysqli_fetch_row(tmbo_query($countSql, 5))[0];
			}
		}
		$titleLabel = $titleCount === null ? "title matches"
		            : ($titleCount >= $numPerPage ? "$numPerPage+" : $titleCount)
		              .($titleCount == 1 ? " title match" : " title matches");

		$query = array("findfile" => $find) + ($images ? array("images" => "1") : ($titlesAsked ? array("images" => "0") : array()));
		$here = Link::content("findfile")."&".http_build_query($query);
		$titlesLink = Link::content("findfile")."&".http_build_query(array("findfile" => $find, "images" => "0"));
		$imagesLink = Link::content("findfile")."&".http_build_query(array("findfile" => $find, "images" => "1"));
?>
<div class="contentbox">
	<div class="heading"><?php
		require("offensive/data/searchQuips.inc");
		echo htmlEscape($quip);
	?></div>
	<?php
		global $activeTab;
		$activeTab = "search";
		tabs();
		searchFormsBox("", "date_desc", $quips[$quip], true);
	?>
</div>
<div class="contentbox">
<?php if($tabs) { ?>
	<div class="heading"><?= $images ? "best matches for" : "file and topic names containing" ?> "<?= htmlEscape($trimmed) ?>"</div>
	<div class="tabs subtabs">
		<div class="<?= $images ? "taboff" : "tabon" ?>"><a href="<?= htmlEscape($titlesLink) ?>"><?= $titleLabel ?></a></div>
		<div class="<?= $images ? "tabon" : "taboff" ?>"><a href="<?= htmlEscape($imagesLink) ?>" data-image-search>image content</a></div>
	</div>
<?php } ?>
	<div class="bluebox<?= $thumbs ? " grid_thumbs" : "" ?>"<?= $thumbs ? thumbnailSizeAttr() : "" ?>>
		<div id="commands">
			<?= listOptions($here."&view=list", $here."&view=thumbs", $thumbs ? thumbnailSize() : "list") ?>
		</div>
<?php
		if($images) {
?>
		<p data-searching>searching image content…</p>
<?php
			// send the page so far, so the message above shows while the
			// picture search runs. theme.css hides it once what follows it
			// arrives.
			if(ob_get_level() > 0) {
				ob_flush();
			}
			flush();

			// pictures that look like what was typed, best match first
			$pictures = array();
			$picturesError = null;
			try {
				$pictures = imageSearchUploads(imageSearchIds($find));
			} catch(Exception $e) {
				if($e->getCode() == 429) {
					$picturesError = "You already have a search running. Try again in a moment.";
				} else if($e->getCode() == 503) {
					$picturesError = "Picture search isn't working right now. Try again later.";
				} else {
					throw $e;
				}
			}
			$pictures = array_slice($pictures, 0, IMAGE_SEARCH_SHOWN);

			if($picturesError !== null) {
				?><p><?= htmlEscape($picturesError) ?></p><?php
			} else if(count($pictures) == 0) {
				?><p>No dice, but thanks for playing.</p><?php
			} else {
				?><ul<?= $thumbs ? "" : ' class="imagelist"' ?>><?php
				foreach($pictures as $upload) {
					require($thumbs ? "offensive/templates/thumbitem_file.inc" : "offensive/templates/listitem_file.inc");
				}
				?></ul><?php
			}
?>
	</div>
</div>
<?php
			return;
		}


		if( mysqli_num_rows( $result ) == 0 ) {
			?><p>No dice, but thanks for playing.</p><?php
		} else {
			?><ul<?= $thumbs ? "" : ' class="imagelist"' ?>><?php
		}

		// rows like the images tab's list and thumbnails. a discussion has
		// no votes and no thumbnail: in the list its bubble goes before the
		// title, like a user's contributions, and among the thumbnails a big
		// bubble stands in for its thumbnail.
		while( $row = mysqli_fetch_assoc( $result ) ) {
			$upload = new Upload($row);
			if($upload->type() != 'topic') {
				require($thumbs ? "offensive/templates/thumbitem_file.inc" : "offensive/templates/listitem_file.inc");
				continue;
			}
			if($thumbs) {
				require("offensive/templates/thumbitem_topic.inc");
				continue;
			}
?>
			<li data-fileid="<?= $upload->id() ?>">
				<div><a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel(false) ?></a> <a href="<?= Link::upload($upload) ?>"><?= $upload->htmlFilename() ?></a></div>
				<div></div>
				<time datetime="<?= $upload->timestamp() ?>">started by <?= htmlEscape($upload->uploader()->username()) ?> <?= time_ago($upload->timestamp()) ?> ago</time>
			</li>
<?php
		}

		if( mysqli_num_rows( $result ) > 0 ) {
			?></ul><?php
		}

		$pageLink = function($p) use ($query) {
			return Link::content("findfile")."&".http_build_query($query + array("p" => $p));
		};
?>
		<div id="commands">
			<div>
				<?php if( $page > 0 ) { ?>
					<a href="<?= htmlEscape($pageLink($page - 1)) ?>">&laquo; <b>previous page</b></a>
				<?php } ?>
			</div>
			<div>
				<?php if( mysqli_num_rows( $result ) == $numPerPage ) { ?>
					<a href="<?= htmlEscape($pageLink($page + 1)) ?>"><b>next page</b></a> &raquo;
				<?php } ?>
			</div>
		</div>
	</div>
</div>
<?php
	}

?>

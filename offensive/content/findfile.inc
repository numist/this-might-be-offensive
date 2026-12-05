<?php
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once( 'offensive/assets/functions.inc' );
	require_once('offensive/assets/classes.inc');
	require_once('offensive/assets/tabs.inc');
	require_once('offensive/assets/searchForms.inc');

	function start() {
		mustLogIn();
		
		if(!isset($_REQUEST['findfile']))
			header("Location: ./");
	}

	function head() {
		JS::add("/offensive/js/finduser.js");
	}

	function head_post_js() {
		?>
		<script type="text/javascript">
			// the viewer's thumbnail filters (tmbolib.js)
			document.addEventListener("DOMContentLoaded", hideFilteredThumbnails);
		</script>
		<?php
	}

	function body() {
// XXX: _REQUEST['since'] gives a lower timestamp bound -- I forget why I wanted this...

		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ?
			    $_REQUEST['p'] : 0;
		$start = $page * $numPerPage;
		$find = $_REQUEST['findfile'];
		$thumbs = listViewThumbs();
		$here = Link::content("findfile")."&".http_build_query(array("findfile" => $find));
	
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
	<div class="bluebox<?= $thumbs ? " grid_thumbs" : "" ?>"<?= $thumbs ? thumbnailSizeAttr() : "" ?>>
		<div id="commands">
			<div><?= viewLinks($here."&view=list", $here."&view=thumbs", $thumbs ? thumbnailSize() : "list") ?></div>
		</div>
<?php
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

		$pageLink = function($p) use ($find) {
			return Link::content("findfile")."&".http_build_query(array("findfile" => $find, "p" => $p));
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
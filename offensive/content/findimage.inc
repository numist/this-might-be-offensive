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

		if(!isset($_REQUEST['findimage']) || !imageSearchEnabled())
			header("Location: ./?c=search");
	}

	function head() {
		JS::add("/offensive/js/finduser.js");
	}

	function body() {
		$numPerPage = 50;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ? max(0, (int)$_REQUEST['p']) : 0;
		$find = trim($_REQUEST['findimage']);
		$thumbs = listViewThumbs();
		$here = Link::content("findimage")."&".http_build_query(array("findimage" => $find));

		$error = null;
		$uploads = array();
		try {
			$uploads = imageSearchUploads(imageSearchIds($find));
		} catch(Exception $e) {
			if($e->getCode() == 400) {
				$error = "Describe a picture to search for, e.g. \"a dog on a beach\".";
			} else if($e->getCode() == 429) {
				$error = "You already have a search running. Try again in a moment.";
			} else if($e->getCode() == 503) {
				$error = "Image search isn't working right now. Try again later.";
			} else {
				throw $e;
			}
		}
		$more = count($uploads) > ($page + 1) * $numPerPage;
		$uploads = array_slice($uploads, $page * $numPerPage, $numPerPage);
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
			<?= listOptions($here."&view=list", $here."&view=thumbs", $thumbs ? thumbnailSize() : "list") ?>
		</div>
<?php
		if($error !== null) {
			?><p><?= htmlEscape($error) ?></p><?php
		} else if(count($uploads) == 0) {
			?><p><?= $page == 0 ? "No dice, but thanks for playing." : "No more results." ?></p><?php
		} else {
			// best match first, like the images tab's list and thumbnails
			?><ul<?= $thumbs ? "" : ' class="imagelist"' ?>><?php
			foreach($uploads as $upload) {
				require($thumbs ? "offensive/templates/thumbitem_file.inc" : "offensive/templates/listitem_file.inc");
			}
			?></ul><?php
		}

		$pageLink = function($p) use ($find) {
			return Link::content("findimage")."&".http_build_query(array("findimage" => $find, "p" => $p));
		};
?>
		<div id="commands">
			<div>
				<?php if( $page > 0 ) { ?>
					<a href="<?= htmlEscape($pageLink($page - 1)) ?>">&laquo; <b>previous page</b></a>
				<?php } ?>
			</div>
			<div>
				<?php if( $more ) { ?>
					<a href="<?= htmlEscape($pageLink($page + 1)) ?>"><b>next page</b></a> &raquo;
				<?php } ?>
			</div>
		</div>
	</div>
</div>
<?php
	}
?>
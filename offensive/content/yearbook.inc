<?php
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();

	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'offensive/assets/classes.inc' );
	require_once( 'offensive/assets/core.inc' );
	require_once( 'offensive/assets/picContext.inc' );

	function start() {
		mustLogIn();
	}

	function head() {
		CSS::add("/styles/grid.css");
		JS::add("/offensive/js/pickuplink_visibility.js");
		JS::add("/offensive/js/lazyload_bottom.js");
	}

	function head_post_js() {
		?>
		<script type="text/javascript">
			// the viewer's thumbnail filters (tmbolib.js), on this page and on
			// the ones lazyload_bottom.js adds to it
			document.addEventListener("DOMContentLoaded", function() {
				hideFilteredThumbnails();
				var list = document.querySelector("#grid-container ul");
				if(list) {
					new MutationObserver(hideFilteredThumbnails).observe(list, { childList: true });
				}
			});
		</script>
		<?php
	}

	function body() {
?>
<div class="contentbox">
	<div class="heading">the beautiful people.</div>
<?php
		tabs();
?>
		<div class="bluebox">
			<?php yearbook(); ?>
		</div>
	</div>
<?php
	}

	// the photos as the images tab shows uploads: thumbnails with their
	// titles (whose photo it is) under them by default, or as a list with
	// &view=list. the sort is remembered; the view isn't, like a user's
	// contributions.
	function yearbook() {
		// the sorts offered. core_getyearbook() and the pic page also take
		// uname_desc and date_asc
		$sorts = array("uname_asc" => "username", "date_desc" => "newest");
		$valid = array("uname_asc", "uname_desc", "date_desc", "date_asc");

		// get the default from user prefs. "date" is the outdated name of
		// "date_desc"
		$defaultSort = me()->getPref("sortorder_yearbook") ?: "uname_asc";
		if($defaultSort == "date") {
			$defaultSort = "date_desc";
		}
		$sort = isset($_REQUEST["sort"]) && is_string($_REQUEST["sort"]) ? $_REQUEST["sort"] : $defaultSort;
		if($sort == "date") {
			$sort = "date_desc";
		}
		if(!in_array($sort, $valid, true)) {
			$sort = "uname_asc";
		}
		if($sort != $defaultSort) {
			me()->setPref("sortorder_yearbook", $sort);
		}

		$list = isset($_REQUEST["view"]) && $_REQUEST["view"] === "list";
		$page = isset($_REQUEST["p"]) && is_intger($_REQUEST["p"]) ? (int)$_REQUEST["p"] : 0;

		$result = core_getyearbook(array("sort" => $sort, "limit" => "100", "p" => $page));
		$listLink = yearbookLink($sort, $list);
?>
		<div id="grid-container">
			<div id="commands">
				<div><?php PickupLink::emit() ?></div>
				<div><?= viewLinks(yearbookLink($sort, true), yearbookLink($sort), $list ? "list" : thumbnailSize()) ?></div>
				<div>sort by:
<?php
		$first = true;
		foreach($sorts as $key => $label) {
			echo $first ? "" : " · ";
			$first = false;
			if($key === $sort) {
				?><strong><?= $label ?></strong><?php
			} else {
				?><a href="<?= yearbookLink($key, $list) ?>"><?= $label ?></a><?php
			}
		}
?>
				</div>
			</div>
<?php
		// the pic page steps through the yearbook in this sort, and its
		// index link comes back to this view
		$ctxQuery = yearbookContextQuery($sort, $list);
		if($list) {
?>
			<div class="grid" id="yearbook">
				<ul class="imagelist">
<?php
			foreach($result as $upload) {
				require("offensive/templates/listitem_file.inc");
			}
?>
				</ul>
			</div>
<?php
		} else {
?>
			<div class="grid_thumbs" id="yearbook"<?= thumbnailSizeAttr() ?>>
				<ul>
<?php
			foreach($result as $upload) {
				require("offensive/templates/thumbitem_file.inc");
			}
?>
				</ul>
			</div>
<?php
		}
?>
			<div id="bottom">
				<p id="morelink"><a href="<?= $listLink ?>&p=<?= $page + 1 ?>">more…</a></p>
			</div>
		</div>
<?php
	}
?>
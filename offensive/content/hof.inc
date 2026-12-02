<?php

	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();

	require_once('offensive/assets/tabs.inc');
	require_once('offensive/assets/functions.inc');
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");
	require_once("offensive/assets/hof.inc");
	require_once("offensive/assets/picContext.inc");

	function start() {
		mustLogIn();
	}

	function head() {
		CSS::add("/styles/grid.css");
		JS::add("/offensive/js/lazyload_bottom.js");
	}

	function head_post_js() {
		?>
		<script type="text/javascript">
			// the viewer's thumbnail filters (tmbolib.js), on this page and on
			// the ones lazyload_bottom.js adds to it
			document.addEventListener("DOMContentLoaded", function() {
				hideFilteredThumbnails();
				document.querySelectorAll("#hof .grid_thumbs > ul").forEach(function(list) {
					new MutationObserver(hideFilteredThumbnails).observe(list, { childList: true });
				});
			});
		</script>
		<?php
	}

	// whether the thumbnail view was asked for (&view=thumbs), like a
	// user's contributions. not remembered.
	function hofThumbs() {
		return isset($_REQUEST['view']) && $_REQUEST['view'] === "thumbs";
	}
	// a year to show on its own, from ?y=, or false for the other views.
	function hofYear() {
		if(!isset($_REQUEST['y']) || !is_intger($_REQUEST['y'])) {
			return false;
		}
		$year = (int)$_REQUEST['y'];
		return $year >= 1997 && $year <= (int)date("Y") ? $year : false;
	}

	// the first year with any images, so the per-year view knows where to stop.
	// t_t_id starts with type and timestamp, so this reads one index entry.
	function hofFirstYear() {
		$result = tmbo_query("SELECT YEAR(MIN(timestamp)) AS yr FROM offensive_uploads WHERE type = 'image'");
		$row = mysqli_fetch_assoc($result);
		return $row && $row['yr'] ? (int)$row['yr'] : (int)date("Y");
	}

	// a ranked list of uploads, given as rank => Upload in rank order.
	// $ctxQuery goes on each pic page link, so the pic page steps
	// through this list. with $thumbs, it's thumbnails like the images
	// tab's, in rank order, without the rank numbers.
	function hofList($ranked, $start, $ctxQuery, $thumbs) {
		if($thumbs) {
?>
				<div class="grid_thumbs"<?= thumbnailSizeAttr() ?>>
				<ul>
<?php
		} else {
?>
				<ol start="<?= $start ?>">
<?php
		}
		foreach($ranked as $rank => $upload) {
			// cellophane doesn't want her images in the hof;
			// this is a quick hack to omit them.
			if( $upload->uploader()->id() == 1138 ) {
				continue;
			}
			if($thumbs) {
				require("offensive/templates/thumbitem_file.inc");
				continue;
			}
			// every row says its rank, so a gap left by a hidden upload doesn't
			// renumber the rest. grid.css shows it from the value attribute.
?>
					<li data-fileid="<?= $upload->id() ?>" value="<?= $rank ?>">
						<div><a href="<?= Link::upload($upload).$ctxQuery ?>"><?= $upload->htmlFilename() ?></a></div>
						<div class="score"><a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel(false) ?><span class="goods"><?= $upload->goods() ?></span></a></div>
						<div>
							<?= htmlEscape($upload->uploader()->username()) ?>
							<time datetime="<?= $upload->timestamp() ?>"><?= time_ago($upload->timestamp()) ?> ago</time>
						</div>
					</li>
<?php
		}
		if($thumbs) {
?>
				</ul>
				</div>
<?php
		} else {
?>
				</ol>
<?php
		}
	}

	function body() {

		$year = hofYear();
		$view = $year ? 'years' : (isset( $_REQUEST['t'] ) ? sqlEscape( $_REQUEST['t'] ) : 'hof');
		$what = $year ? "of $year" : ($view == 'years' ? "of each year" : "of all time");
		$thumbs = hofThumbs();
		// the subtabs and year links keep the view
		$keep = $thumbs ? "&view=thumbs" : "";
		$here = Link::content("hof").query_string("c p view size", "&");
?>
<div class="contentbox">
	<div class="heading">hall of fame: the coolest files <?= $what ?> (according to you).</div>
	<?php tabs(); ?>

	<div class="tabs subtabs">
		<div class="<?= ($view == 'hof' ? 'tabon' : 'taboff') ?>"><a href="<?= Link::content("hof").$keep ?>">all time</a></div>
		<div class="<?= ($view == 'today' ? 'tabon' : 'taboff') ?>"><a href="<?= Link::content("hof") ?>&t=today<?= $keep ?>">past 24 hours</a></div>
		<div class="<?= ($view == 'years' ? 'tabon' : 'taboff') ?>"><a href="<?= Link::content("hof") ?>&t=years<?= $keep ?>">by year</a></div>
	</div>


	<div class="bluebox">
		<div id="grid-container">
			<div id="commands">
				<div><?= viewLinks($here, $here."&view=thumbs", $thumbs ? thumbnailSize() : "list") ?></div>
			</div>
			<div class="grid" id="hof">
<?php
		if($view == 'years' && !$year) {
			foreach(hofYears(10) as $y => $ranked) {
?>
				<h3><a href="<?= Link::content("hof") ?>&y=<?= $y ?><?= $keep ?>"><?= $y ?></a></h3>
<?php
				hofList($ranked, 1, hofContextQuery("years", false, $thumbs), $thumbs);
			}
?>
			</div>
		</div>
	</div>
</div>
<?php
			return;
		}

		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ?
			    $_REQUEST['p'] : 0;
		$args = $_REQUEST;

		if(!array_key_exists("sort", $args)) {
			$args["sort"] = "votes_desc";
		}
		if(!array_key_exists("limit", $args)) {
			$args["limit"] = "100";
		}
		if($view == "today") {
			$args["after"] = time() - (60 * 60 * 24);
		}
		if($year) {
			// strings, not unix times: they're compared in the connection's
			// time zone, the same one YEAR() uses on the by-year view.
			$args["after"] = ($year - 1)."-12-31 23:59:59";
			$args["before"] = ($year + 1)."-01-01 00:00:00";
		}
		if(!array_key_exists("type", $args)) {
			$args["type"] = "image";
		}

		if($year) {
			// newer year on the left, older on the right, like the by-year list
			// reads top to bottom. an empty span holds the side with no year.
?>
				<nav>
					<?= $year < (int)date("Y") ? '<a href="'.Link::content("hof").'&y='.($year + 1).$keep.'" rel="next">« '.($year + 1).'</a>' : '<span></span>' ?>
					<h3><?= $year ?></h3>
					<?= $year > hofFirstYear() ? '<a href="'.Link::content("hof").'&y='.($year - 1).$keep.'" rel="prev">'.($year - 1).' »</a>' : '<span></span>' ?>
				</nav>
<?php
		}

		// the list numbers the rows, starting from this page's first rank.
		$first = $page * $numPerPage + 1;
		$ranked = array();
		foreach(core_getuploads($args) as $i => $upload) {
			$ranked[$first + $i] = $upload;
		}
		hofList($ranked, $first, hofContextQuery($view, $year, $thumbs), $thumbs);
?>
			</div>
				<div id="bottom">
					<?php
						// next page!
						$args = $_GET;
						if(array_key_exists("p", $args)) {
							$args["p"]++;
						} else {
							$args["p"] = 1;
						}
					?>
					<p id="morelink"><a href="<?= $_SERVER['SCRIPT_NAME'] ?>?<?= http_build_query($args) ?>">more…</a></p>
				</div>
			</div>
	</div>
</div>
<?php
	}
?>

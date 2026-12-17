<?php
	// Include, and check we've got a connection to the database.
	include_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once( 'offensive/assets/tabs.inc' );
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");
	require_once("offensive/assets/picContext.inc");

	function start() {
		mustLogIn();

		if(date("m-d") == "04-01") {
			//header("Location: …");
			//exit;
		}

		// prevent changing preferred view if certain arguments are set
		if(!array_key_exists("userid", $_REQUEST))
			me()->setPref("index", "thumbs");
	}

	function head() {
		?>
		<link id="gallery" rel="alternate" href="<?= Link::rss("pic") ?>&gallery=true" type="application/rss+xml" title="PicLens feed" />
		<link rel="alternate" type="application/rss+xml" title="image stream" href="<?= Link::rss("pic") ?>" />
		<link rel="alternate" type="application/rss+xml" title="daily archives" href="<?= Link::rss("zip") ?>" />
		<?php
		CSS::add("/styles/grid.css");
		JS::add("/offensive/js/lazyload_bottom.js");
		JS::add("/offensive/js/imagelist_realtime.js");
	}

	function head_post_js() {
		?>
		<script type="text/javascript">
			// the viewer's thumbnail filters (tmbolib.js), on this page and on
			// the ones lazyload_bottom.js adds to it
			document.addEventListener('DOMContentLoaded', function() {
				hideFilteredThumbnails();
				const list = document.querySelector('#thumbnails > ul');
				if(list) {
					new MutationObserver(hideFilteredThumbnails).observe(list, { childList: true });
				}
			});

			getSocket("<?php $t = new Token("realtime"); echo $t->tokenid(); ?>", function(socket) {
				imageListRealtime(socket, {
					list: '#thumbnails > ul',
					view: 'thumb',
					sort: <?= json_encode(imagesListSort()) ?>,
					firstPage: <?= isset($_REQUEST["p"]) && $_REQUEST["p"] > 0 ? "false" : "true" ?>,
					comments: <?= json_encode(Link::content("comments")) ?>
				});
			});
		</script>
		<?php
	}

	function body() {
		// TODO: remove in a couple of months, to give people a chance to re-set their keybindings.
		require("offensive/data/keynav.inc");
		require_once("offensive/assets/keyPrefs.inc");
		$keysNeedUpdate = false;
		foreach($key_options as $option => $foo) {
			if($option == "noselect") continue;
			$keys = keyPrefGet(me(), $option);
			if($keys !== null) {
				foreach($keys as $key) {
					if($key & KEY_META_AWARE == 0) {
						$keysNeedUpdate = true;
						break;
					}
				}
			}
			if($keysNeedUpdate) break;
		}
		if($keysNeedUpdate) {
			box("You're using custom key shortcuts which should be updated to be modifier-key-aware.<br />
			Please update them in your <a href=\"".Link::content("settings")."\">settings</a>.", "It'll only take a few seconds…");
		}
		
		$numPerPage = 100;

		$args = $_REQUEST;

		if(!array_key_exists("limit", $args)) {
			$args["limit"] = $numPerPage;
		}
		if(!array_key_exists("type", $args)) {
			$args["type"] = "image";
		}
		// newest first, or by latest comment (core_getuploads() checks it)
		$sort = imagesListSort();
		$args["sort"] = $sort;
		if($args["type"] == "topic") {
			trigger_error("topics do not have thumbnails", E_USER_ERROR);
		}

		// newest first, the thumbnails where you left off are marked
		PickupLink::markRows($sort == "date_desc");
?>
<div class="contentbox">
	<div class="heading">
	
	    <?php
			require("offensive/data/quips.inc");
			echo $quip;
	
			// employee of the month insertion
			$employee = get_include_path()."/offensive/employeeOfTheMonth.txt";
			if(file_exists($employee) && time() - filemtime($employee) < 172800) {
			    require("offensive/employeeOfTheMonth.txt");
			}
		?>
	
	</div>

<?php
	global $activeTab;
	$activeTab = "images";
	tabs();
?>

	<div class="bluebox">
		<div id="grid-container">
			<div id="commands">
				<div><?php PickupLink::emit(); ?></div>
				<?= imagesListOptions("thumbs", $sort) ?>
			</div>
			<div class="grid_thumbs" id="thumbnails"<?= thumbnailSizeAttr() ?>>
				<ul>
				<?php
					$result = core_getuploads($args);
					$output = 0;
	
					foreach( $result as $upload ) {
						// by latest comment, the pic page steps through this list
						$ctxQuery = $sort == "commented_desc" ? commentedContextQuery($upload->last_comment())
						           : ($sort == "favorites_desc" ? favoritedContextQuery() : "");
						require("offensive/templates/thumbitem_file.inc");
					} ?>
				</ul>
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

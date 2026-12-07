<?php
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once( 'offensive/assets/functions.inc' );
	require_once( 'offensive/assets/tabs.inc' );

	function title() {
		global $filename;
		return "[ tmbo ] : subscriptions";
	}

	function start() {
		mustLogIn();
	}

	function head() {
		CSS::add("/styles/grid.css");
		JS::add("/offensive/js/prep_evenodd.js");
		JS::add("/offensive/js/lazyload_bottom.js");
	}

	function head_post_js() {
		?>
		<script type="text/javascript">
			// the viewer's thumbnail filters (tmbolib.js), also on thumbnails the
			// "more…" link loads in (lazyload_bottom.js)
			document.addEventListener("DOMContentLoaded", function() {
				hideFilteredThumbnails();
				const list = document.querySelector("#subscriptions.grid_thumbs > ul");
				if(list) {
					new MutationObserver(hideFilteredThumbnails).observe(list, { childList: true });
				}
			});
		</script>
		<?php
	}

	function body() {
		$usrid = me()->id();

		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ?
			    $_REQUEST['p'] : 0;
		$start = $page * $numPerPage;

		// latest comment first, so a thread read from the unread list a moment
		// ago is near the top. last_comment counts text comments only, like
		// the images list's sort, and threads without any go last.
		$sort = isset($_GET["sort"]) && $_GET["sort"] === "date_desc" ? "date_desc" : "commented_desc";
		$order = $sort == "date_desc"
		       ? "u.id DESC"
		       : "ca.last_comment IS NULL, ca.last_comment DESC, u.id DESC";

		// list or thumbnails, like the images tab and search (listViewThumbs())
		$thumbs = listViewThumbs();

		// the upload and its counts, for the thumbnails (thumbitem_*.inc)
		$sql = "SELECT DISTINCT u.*, users.username AS user_username,
				ca.good AS goods, ca.bad AS bads, ca.tmbo AS tmbos, ca.repost AS tiars,
				ca.comments, ca.last_comment
			FROM offensive_subscriptions s
				JOIN offensive_uploads u ON s.fileid = u.id
				JOIN users ON users.userid = u.userid
				LEFT JOIN offensive_count_cache ca ON ca.threadid = s.fileid
			WHERE s.userid=$usrid
			ORDER BY $order
			LIMIT $start, $numPerPage";

		$result = tmbo_query( $sql );
?>
	<div class="contentbox">
		<div class="heading">
			subscriptions.
		</div>

<?php
		global $activeTab;
		$activeTab = "discussions";
		tabs();
?>

		<div class="bluebox">
			<div id="commands">
<?php
		$here = Link::content("subscriptions").($sort == "date_desc" ? "&sort=date_desc" : "");
		$sorts = array(
			"commented_desc" => array("latest comment", Link::content("subscriptions")),
			"date_desc" => array("newest thread", Link::content("subscriptions")."&sort=date_desc"),
		);
?>
				<?= listOptions($here."&view=list", $here."&view=thumbs", $thumbs ? thumbnailSize() : "list", $sorts, $sort) ?>
			</div>
			<div id="grid-container">
				<div class="<?= $thumbs ? "grid_thumbs" : "grid" ?>" id="subscriptions"<?= $thumbs ? thumbnailSizeAttr() : "" ?>>
					<ul>
<?php
		while( $row = mysqli_fetch_assoc( $result ) ) {
			if($thumbs) {
				// a discussion has no thumbnail: a big comment bubble stands in
				$upload = new Upload($row);
				// the latest comment only when the list is sorted by it: the
				// list view always shows it, but it crowds a thumbnail
				$latestComment = $sort == "commented_desc" ? latestTextComment($upload->id()) : null;
				require($upload->type() == "topic" ? "offensive/templates/thumbitem_topic.inc" : "offensive/templates/thumbitem_file.inc");
				continue;
			}
			$row['fileid'] = $row['id'];
			$row['filename'] = htmlEscape($row['filename']);
			$latestComment = latestTextComment($row['fileid']);
			?>
						<li data-fileid="<?= $row['fileid'] ?>">
							<div class="col">
								<a href="<?= Link::thread($row['fileid']) ?>"><?= $row['filename'] ?></a>
							</div>
							<div class="col">
								<a href="subscribe.php?un=1&fileid=<?= $row['fileid'] ?>" title="take this thread off my 'unread comments' watch list.">unsubscribe</a>
							</div>
							<?php latestCommentLines($row['fileid'], $latestComment); ?>
						</li>
			<?php } ?>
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
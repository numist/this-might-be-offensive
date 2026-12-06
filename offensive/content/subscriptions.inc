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

	/*
	 * the newest comment with text in a thread: its id, time, author and text,
	 * the author and text null if the viewer squelched them. votes alone don't count, as
	 * with the sort (offensive_count_cache.last_comment). walks the thread's
	 * comments newest first, so it stops at the first one with text.
	 */
	function lastTextComment($fileid) {
		$fileid = (int)$fileid;
		$result = tmbo_query("SELECT c.id, c.userid, c.timestamp, c.comment, u.username
		                      FROM offensive_comments c JOIN users u ON u.userid = c.userid
		                      WHERE c.fileid = $fileid AND c.comment <> ''
		                      ORDER BY c.id DESC LIMIT 1");
		$row = mysqli_fetch_assoc($result);
		if(!$row) return null;
		if(me()->squelched((int)$row['userid'])) {
			$row['username'] = null;
			$row['comment'] = null;
		}
		return $row;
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
		       ? "s.fileid DESC"
		       : "ca.last_comment IS NULL, ca.last_comment DESC, s.fileid DESC";

		$sql = "SELECT DISTINCT s.fileid, u.filename, ca.last_comment
			FROM offensive_subscriptions s
				JOIN offensive_uploads u ON s.fileid = u.id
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
		$sorts = array(
			"commented_desc" => array("latest comment", Link::content("subscriptions")),
			"date_desc" => array("newest thread", Link::content("subscriptions")."&sort=date_desc"),
		);
?>
				<?= listOptions(null, null, null, $sorts, $sort) ?>
			</div>
			<div id="grid-container">
				<div class="grid" id="subscriptions">
					<ul>
<?php
		while( $row = mysqli_fetch_assoc( $result ) ) {
			$row['filename'] = htmlEscape($row['filename']);
			$last = lastTextComment($row['fileid']);
			?>
						<li data-fileid="<?= $row['fileid'] ?>">
							<div class="col">
								<a href="<?= Link::thread($row['fileid']) ?>"><?= $row['filename'] ?></a>
							</div>
							<div class="col">
								<a href="subscribe.php?un=1&fileid=<?= $row['fileid'] ?>" title="take this thread off my 'unread comments' watch list.">unsubscribe</a>
							</div>
							<?php if($last) { ?>
							<time datetime="<?= $last['timestamp'] ?>"><?= $last['username'] === null ? "" : htmlEscape($last['username'])." " ?><a href="<?= Link::thread($row['fileid']) ?>#<?= $last['id'] ?>">commented <?= time_ago($last['timestamp']) ?> ago</a></time>
							<?php if($last['comment'] !== null) { ?>
							<blockquote><?= htmlEscape(remarkPreview($last['comment'])) ?></blockquote>
							<?php } ?>
							<?php } ?>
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
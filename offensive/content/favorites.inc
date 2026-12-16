<?php
	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'offensive/assets/functions.inc' );
	require_once( 'offensive/assets/core.inc' );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();

	// the uploads and discussions a user has favorited (the hearts on the pic
	// and comments pages), newest favorite first, a page at a time. yours by
	// default; &userid= shows someone else's, if they made it public in
	// settings.

	function start() {
		mustLogIn();

		global $them;
		$them = me();
		if(isset($_REQUEST['userid'])) {
			if(!is_intger($_REQUEST['userid'])) {
				header("Location: ".Link::content("favorites"));
				exit;
			}
			$them = new User($_REQUEST['userid']);
			if(!$them->exists()) {
				header("Location: ".Link::content("favorites"));
				exit;
			}
		}
	}

	function title() {
		global $them;
		return "[favorites] : ".$them->username();
	}

	// a page of $usrid's favorites. the favorites come from the
	// userid_created key, newest first.
	function favoritesQuery($usrid, $limit, $offset) {
		$usrid = (int)$usrid;
		$limit = (int)$limit;
		$offset = (int)$offset;
		$sql = str_replace("FROM offensive_uploads up,",
		                   "FROM offensive_favorites f JOIN offensive_uploads up ON up.id = f.fileid,",
		                   uploadsql())
		       ." AND f.userid = $usrid
		       ORDER BY f.created DESC, f.fileid DESC
		       LIMIT $limit OFFSET $offset";
		$result = tmbo_query($sql);
		$uploads = array();
		while($row = mysqli_fetch_assoc($result)) {
			$uploads[] = new Upload($row);
		}
		return $uploads;
	}

	function body() {
		global $them;
		$mine = $them->id() == me()->id();
		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ? max(0, (int)$_REQUEST['p']) : 0;
		$link = Link::content("favorites").($mine ? "" : "&userid=".$them->id());
?>
<div class="contentbox">
	<div class="heading"><?= $mine ? "your" : $them->htmlUsername()."'".(substr($them->username(), -1) == "s" ? "" : "s") ?> favorites.</div>
	<?php tabs(); ?>
	<div class="bluebox">
<?php
		if(!$them->favoritesVisibleTo(me())) {
			?><p><?= $them->htmlUsername() ?> keeps their favorites to themselves.</p><?php
		} else {
			if($mine) {
				?><p><?= me()->getPref("favorites_public") == "1" ? "everyone can see this list." : "only you can see this list." ?> <a href="<?= Link::content("settings") ?>#favorites">change</a></p>
<?php
			}
			// one more than a page, to know whether there is a next one.
			$uploads = favoritesQuery($them->id(), $numPerPage + 1, $page * $numPerPage);
			$more = count($uploads) > $numPerPage;
			if(count($uploads) == 0) {
				?><p><?= $page > 0 ? "that's all of them." : ($mine ? "nothing here yet. the heart on an upload or discussion adds it." : "nothing here yet.") ?></p><?php
			} else {
?>
		<ul class="imagelist">
<?php
				foreach(array_slice($uploads, 0, $numPerPage) as $upload) {
					if($upload->type() != 'topic') {
						require("offensive/templates/listitem_file.inc");
						continue;
					}
					// a discussion's bubble goes before its title, like the
					// discussions list, and its counts column is empty
?>
			<li data-fileid="<?= $upload->id() ?>">
				<div><a href="<?= Link::thread($upload) ?>"><?= $upload->commentLabel(false) ?></a> <a href="<?= Link::thread($upload) ?>"><?= $upload->htmlFilename() ?></a></div>
				<div></div>
				<time datetime="<?= $upload->timestamp() ?>">started by <?= htmlEscape($upload->uploader()->username()) ?> <?= time_ago($upload->timestamp()) ?> ago</time>
			</li>
<?php
				}
?>
		</ul>
<?php
			}
			if($more) {
?>
		<p id="morelink"><a href="<?= $link ?>&p=<?= $page + 1 ?>">more…</a></p>
<?php
			}
		}
?>
	</div>
</div>
<?php
	}
?>
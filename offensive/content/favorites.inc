<?php
	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'offensive/assets/functions.inc' );
	require_once( 'offensive/assets/core.inc' );
	require_once( 'offensive/assets/favorites.inc' );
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

	function head() {
		// paging, and the viewer's thumbnail filters
		JS::add("/offensive/js/contributions_more.js");
	}

	function title() {
		global $them;
		return "[favorites] : ".$them->username();
	}

	function body() {
		global $them;
		$mine = $them->id() == me()->id();
		$visible = $them->favoritesVisibleTo(me());
		$sort = favoritesSort();
		$thumbs = $visible && listViewThumbs();
		$numPerPage = 100;
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ? max(0, (int)$_REQUEST['p']) : 0;
?>
<div class="contentbox">
	<div class="heading"><?= $mine ? "your" : $them->htmlUsername()."'".(substr($them->username(), -1) == "s" ? "" : "s") ?> favorites.</div>
	<?php tabs(); ?>
	<div class="bluebox<?= $thumbs ? " grid_thumbs" : "" ?>"<?= $thumbs ? thumbnailSizeAttr() : "" ?>>
<?php
		if(!$visible) {
			?><p><?= $them->htmlUsername() ?> keeps their favorites to themselves.</p><?php
		} else {
			$sorts = array();
			foreach(favoritesSorts() as $key => $label) {
				$sorts[$key] = array($label, favoritesLink($them, $key, $thumbs));
			}
?>
		<div id="commands">
			<?php if($mine) { ?><div><?= me()->getPref("favorites_public") == "1" ? "everyone can see this list." : "only you can see this list." ?> <a href="<?= Link::content("settings") ?>#favorites">change</a></div><?php } ?>
			<?= listOptions(favoritesLink($them, $sort)."&view=list", favoritesLink($them, $sort, true), $thumbs ? thumbnailSize() : "list", $sorts, $sort) ?>
		</div>
<?php
			// one more than a page, to know whether there is a next one.
			$uploads = favoritesQuery($them->id(), $sort, $numPerPage + 1, $page * $numPerPage);
			$more = count($uploads) > $numPerPage;
			if(count($uploads) == 0) {
				?><p><?= $page > 0 ? "that's all of them." : ($mine ? "nothing here yet. “favorite” on an upload or discussion adds it." : "nothing here yet.") ?></p><?php
			} else {
?>
		<ul<?= $thumbs ? "" : ' class="imagelist"' ?>>
<?php
				// an upload's pic page steps through this list
				$ctxQuery = favoritesContextQuery($them->id(), $sort, $thumbs);
				foreach(array_slice($uploads, 0, $numPerPage) as $upload) {
					// discussions get a comment count tile, as in file search
					// results
					if($thumbs) {
						require($upload->type() == 'topic' ? "offensive/templates/thumbitem_topic.inc" : "offensive/templates/thumbitem_file.inc");
						continue;
					}
					// by latest comment, each row shows that comment, as on
					// the images list
					$latestComment = $sort == "commented" ? latestTextComment($upload->id()) : null;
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
				<?php if($latestComment) {
					latestCommentLines($upload->id(), $latestComment);
				} else { ?>
				<time datetime="<?= $upload->timestamp() ?>">started by <?= htmlEscape($upload->uploader()->username()) ?> <?= time_ago($upload->timestamp()) ?> ago</time>
				<?php } ?>
			</li>
<?php
				}
?>
		</ul>
<?php
			}
			if($more) {
?>
		<p id="morelink"><a href="<?= favoritesLink($them, $sort, $thumbs) ?>&p=<?= $page + 1 ?>">more…</a></p>
<?php
			}
		}
?>
	</div>
</div>
<?php
	}
?>
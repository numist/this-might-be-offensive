<?php
	/*
	 * the earlier versions of an edited comment, oldest first, for the
	 * "edited" link under it (templates/comment_parts.inc). with javascript
	 * the link opens the same list under the comment instead
	 * (offensive/js/commentedit.js).
	 */
	require_once("admin/mysqlConnectionInfo.inc");
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/functions.inc");
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/tabs.inc");

	function title() {
		return "edited comment";
	}

	function start() {
		global $historyComment, $history;
		mustLogIn();

		$id = isset($_GET["id"]) ? $_GET["id"] : null;
		if(!is_intger($id)) {
			header("Location: ".Link::mainpage());
			exit;
		}
		$historyComment = new Comment((int)$id);
		if(!$historyComment->exists() || !$historyComment->upload()->exists()) {
			require("offensive/404.php");
		}
		$history = core_getcommentrevisions(array("id" => (int)$id));
	}

	function body() {
		global $historyComment, $history;
		$comment = $historyComment;
?>
<div class="contentbox">
	<div class="heading"><?= $comment->commenter()->htmlUsername() ?>'s comment in <a href="<?= Link::comment($comment) ?>"><?= $comment->upload()->htmlFilename() ?></a></div>
	<?php
		// the comments page's tabs, so phones get the bottom bar
		global $activeTab;
		$activeTab = "discussions";
		tabs();
	?>
	<div class="bluebox">
		<p>
			<?php if(count($history) > 1) { ?>
				<label><input type="checkbox" switch name="show_diff" checked> show diff</label>
			<?php } ?>
			<a href="<?= Link::comment($comment) ?>" aria-label="close the history">×</a>
		</p>
		<ol class="comment_history" aria-label="versions of this comment, oldest first">
			<?php foreach($history as $i => $version) { ?>
				<li>
					<div class="timestamp"><?= htmlEscape($version["timestamp"]) ?><?= $i == count($history) - 1 ? " (current)" : "" ?></div>
					<?php if($version["diff"] !== null) { ?>
						<div data-version="changes"><?= $version["diff"] ?></div>
						<div data-version="text"><?= $version["html"] ?></div>
					<?php } else { ?>
						<div><?= $version["html"] ?></div>
					<?php } ?>
				</li>
			<?php } ?>
		</ol>
	</div>
</div>
<?php
	}
?>
